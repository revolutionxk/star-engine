#include "settings_window.hpp"

#include <algorithm>
#include <cmath>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include "../core/preferences.hpp"
#include "../editor_window.hpp"
#include "action_list.hpp"
#include "layer_list.hpp"
#include "star/application/application.hpp"
#include "star/core/logger.hpp"
#include "star/core/version.hpp"
#include "star/graphics/device.hpp"
#include "star/platform/system.hpp"
#include "star/ui/canvas.hpp"
#include "themes.hpp"

namespace star::editor {
    SettingsWindow::SettingsWindow(EditorWindow& editor, Preferences& preferences, PropertyInstancer& instancer,
                                   const std::vector<platform::Menu>& menus)
        : m_editor(editor), m_preferences(preferences),
          m_window(
              editor.ui(), "settings",
              {.title = "Settings", .video_mode = {.size = {780.0f, 540.0f}}, .title_bar = platform::TitleBar::Custom}),
          m_popups(m_window.canvas()), m_colors(m_window.canvas(), m_popups), m_sheet(instancer, m_popups, m_colors),
          m_pages({{"appearance", "Appearance", "/icons/palette.svg"},
                   {"scene", "Scene view", "/icons/axis-3d.svg"},
                   {"graphics", "Graphics", "/icons/monitor.svg"},
                   {"shortcuts", "Shortcuts", "/icons/keyboard.svg"},
                   {"start", "Start", "/icons/play.svg"},
                   {"project", "Project", "/icons/folder-open.svg"},
                   {"about", "About", "/icons/info.svg"}}),
          m_page("appearance") {
        std::vector<Theme> themes;
        for (const auto& [id, label] : THEMES)
            themes.push_back({id, label});
        m_themes = std::move(themes);
        m_levels = std::vector<Level>{{"Low", "Old computers, battery"},
                                      {"Medium", "Most laptops"},
                                      {"High", "Most computers"},
                                      {"Ultra", "Strong graphics cards"}};
        auto& types = reflection::TypeRegistry::instance();
        types.register_type<rendering::RenderQuality>();
        types.register_type<application::GraphicsSettings>();
        for (const auto& menu : menus)
            collect_shortcuts(menu.items());

        show_in(canvas().create_model("settings"));
        show_page();
        const auto document = canvas().open("editor/settings.rml");
        if (!document) {
            STAR_LOG_ERROR(LogCategory::Editor, "{}", describe(document.error()));
            return;
        }
        (*document)->Show();
        m_popups.attach(*(*document)->GetElementById("popups"));
        m_window.window().set_drag_test([&context = canvas().context()](const Vector2& point) {
            const auto* element = context.GetElementAtPoint({point.x, point.y});
            return element && element->IsClassSet("grab");
        });
    }

    void SettingsWindow::go_to(const std::string& page) {
        m_page = page;
        m_query = std::string{};
    }

    void SettingsWindow::collect_shortcuts(const std::vector<platform::MenuItem>& items) {
        auto shortcuts = *m_shortcuts;
        for (const auto& item : items)
            if (const auto keys = platform::describe(item.shortcut); !keys.empty())
                shortcuts.push_back({item.label, keys});
        m_shortcuts = std::move(shortcuts);
    }

    void SettingsWindow::show_in(ui::Model& model) {
        auto& window = m_window.window();
        m_has_own_buttons = !window.has_system_buttons();
        m_version = std::string{VERSION};
        m_graphics = m_editor.device().name();

        model.show("pages", m_pages);
        model.show("page", m_page);
        model.show("title", m_title);
        model.show("query", m_query);
        model.show("themes", m_themes);
        model.show("levels", m_levels);
        model.show("level", m_level);
        model.show("shortcuts", m_shortcuts);
        model.show("version", m_version);
        model.show("graphics", m_graphics);
        model.show("buttons_width", m_buttons_width);
        model.show("has_own_buttons", m_has_own_buttons);
        model.show("preferences", m_preferences);
        model.on("go_to", [this](const std::string& page) { go_to(page); });
        model.on("use_level", [this](const int level) {
            m_preferences.graphics.quality = rendering::RenderQuality::of(static_cast<rendering::QualityLevel>(level));
        });
        model.on("close", [&window] { window.request_close(); });
        m_sheet.show_in(model);
    }

    template<typename T>
    static Binding<T> setting(Preferences& preferences, T Preferences::* member) {
        return {.get = [&preferences, member] { return preferences.*member; },
                .set = [&preferences, member](const T& value) { preferences.*member = value; }};
    }

    void SettingsWindow::add_interface() {
        auto& list = m_sheet.add_section("Interface", "sliders-horizontal", "a").properties;
        list.add_number("Size", setting(m_preferences, &Preferences::zoom), {.step = 0.01f, .min = 0.8f, .max = 1.5f},
                        Edit::untracked());
        list.add_switch("Reduce motion", setting(m_preferences, &Preferences::reduce_motion)).tip =
            "The interface stops moving. It also follows the setting of the system";
    }

    void SettingsWindow::add_scene_view() {
        const auto edit = Edit::untracked();
        auto& camera = m_sheet.add_section("Camera", "camera", "o").properties;
        camera.add_number("Flying speed", setting(m_preferences, &Preferences::fly_speed),
                          {.step = 0.1f, .min = 0.5f, .max = 50.0f, .decimals = 1, .unit = " m/s"}, edit);
        camera.add_number("Speed with Shift", setting(m_preferences, &Preferences::fly_boost),
                          {.step = 0.05f, .min = 1.0f, .max = 10.0f, .decimals = 1, .unit = " times"}, edit);
        camera.add_number("Turning speed", setting(m_preferences, &Preferences::look_speed),
                          {.step = 0.01f, .min = 0.1f, .max = 4.0f}, edit);
        camera.add_number("Field of view", setting(m_preferences, &Preferences::field_of_view),
                          {.step = 0.5f, .min = 20.0f, .max = 110.0f, .decimals = 0, .unit = "\u00b0"}, edit);

        auto& shown = m_sheet.add_section("Visible in the scene", "eye", "b").properties;
        shown.add_switch("Grid", setting(m_preferences, &Preferences::show_grid));
        shown.add_switch("Icons", setting(m_preferences, &Preferences::show_icons));
        shown.add_switch("Shapes of the selection", setting(m_preferences, &Preferences::show_outlines));
        shown.add_switch("Colliders", setting(m_preferences, &Preferences::show_colliders));

        auto& snapping = m_sheet.add_section("Snapping", "magnet", "k");
        snapping.toggle = Toggle{setting(m_preferences, &Preferences::snaps), edit};
        snapping.properties.add_number("Move", setting(m_preferences, &Preferences::snap_move),
                                       {.step = 0.01f, .min = 0.01f, .max = 10.0f, .unit = " m"}, edit);
        snapping.properties.add_number("Rotate", setting(m_preferences, &Preferences::snap_turn),
                                       {.step = 0.5f, .min = 1.0f, .max = 90.0f, .decimals = 0, .unit = "\u00b0"},
                                       edit);
        snapping.properties.add_number("Scale", setting(m_preferences, &Preferences::snap_scale),
                                       {.step = 0.01f, .min = 0.01f, .max = 2.0f}, edit);
    }

    void SettingsWindow::add_graphics() {
        const auto& types = reflection::TypeRegistry::instance();
        const auto edit = Edit::untracked();
        auto& graphics = m_preferences.graphics;

        auto& frames = m_sheet.add_section("Frame rate", "gauge", "g").properties;
        frames.add_fields(*types.find<application::GraphicsSettings>(), [&graphics] { return &graphics; }, edit);

        auto& quality = m_sheet.add_section("Quality", "sparkles", "b").properties;
        auto& scale = graphics.quality.render_scale;
        quality
            .add_number("Resolution",
                        {.get = [&scale] { return scale * 100.0f; },
                         .set = [&scale](const f32& percent) { scale = percent * 0.01f; }},
                        {.step = 0.5f, .min = 50.0f, .max = 100.0f, .decimals = 0, .unit = " %"}, edit)
            .tip = "Share of the screen that is drawn. The rest is rebuilt from the frames before";
        quality.add_fields(
            *types.find<rendering::RenderQuality>(), [&graphics] { return &graphics.quality; }, edit, "render_scale");
    }

    void SettingsWindow::add_start() {
        m_sheet.add_section("When the editor opens", "play", "g")
            .properties.add_switch("Open the last project", setting(m_preferences, &Preferences::reopen_project));
    }

    void SettingsWindow::add_project() {
        const auto* project = m_editor.projects().active();
        if (!project)
            return;
        auto& list = m_sheet.add_section(project->name(), "folder-open", "g").properties;
        const auto text = [](std::string value) { return [value = std::move(value)] { return value; }; };
        list.add_asset("Folder", "folder", text(project->root().string()), nullptr);
        list.add_asset("First scene", "clapperboard", text(project->default_scene()), nullptr);
        list.add_button("Show in folder", [root = project->root()] { platform::show_file(root); });

        auto& projects = m_editor.projects();
        auto& physics = m_sheet.add_section("Physics", "weight", "o").properties;
        physics
            .add_number("Steps per second",
                        {.get = [&projects] { return static_cast<f32>(projects.settings().physics_rate); },
                         .set =
                             [&projects](const f32& rate) {
                                 projects.settings().physics_rate =
                                     physics::usable_step_rate(static_cast<u32>(std::lround(std::max(rate, 0.0f))));
                             }},
                        {.step = 0.5f,
                         .min = static_cast<f32>(physics::SLOWEST_STEP_RATE),
                         .max = static_cast<f32>(physics::FASTEST_STEP_RATE),
                         .decimals = 0},
                        {.begin = [] {}, .commit = [this] { save_project(); }})
            .tip = "More steps are smoother and cost more. The frame rate does not change them";

        add_collision_layers(
            m_sheet.add_section("Collision layers", "layers", "o").properties,
            {.layers = [&projects]() -> physics::CollisionLayers& { return projects.settings().collision_layers; },
             .save = [this] { save_project(); },
             .show_again = [this] { m_shown_page.clear(); }});
        add_input_actions(
            m_sheet.add_section("Input actions", "keyboard", "g").properties,
            {.actions = [&projects]() -> platform::GameActions& { return projects.settings().input_actions; },
             .input = application::Application::instance().input(),
             .save = [this] { save_project(); },
             .show_again = [this] { m_shown_page.clear(); }});
    }

    void SettingsWindow::save_project() const {
        auto& projects = m_editor.projects();
        if (const auto saved = projects.save(); !saved)
            m_editor.notifications().error("The project was not saved", describe(saved.error()));
        if (m_editor.play_state() != PlayState::Editing)
            m_editor.simulation().use(projects.settings());
    }

    void SettingsWindow::show_page() {
        m_shown_page = *m_page;
        m_shown_search = *m_query;
        const bool is_searching = !m_shown_search.empty();
        const auto shows = [&](const std::string_view page) { return is_searching || m_shown_page == page; };
        m_title = is_searching ? "Results" : std::ranges::find(*m_pages, m_shown_page, &Page::id)->label;

        m_sheet.clear();
        if (shows("appearance"))
            add_interface();
        if (shows("scene"))
            add_scene_view();
        if (shows("graphics"))
            add_graphics();
        if (shows("start"))
            add_start();
        if (shows("project"))
            add_project();
        m_sheet.search(m_shown_search);
        m_sheet.publish();
    }

    void SettingsWindow::update() {
        if (m_shown_page != *m_page || m_shown_search != *m_query)
            show_page();
        m_buttons_width = m_window.window().system_buttons_width();
        const auto level = m_preferences.graphics.quality.level();
        m_level = level ? static_cast<int>(*level) : -1;
        m_popups.update();
        m_sheet.refresh();
    }
} // namespace star::editor
