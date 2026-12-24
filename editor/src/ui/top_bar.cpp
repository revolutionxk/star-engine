#include "top_bar.hpp"

#include <spdlog/fmt/fmt.h>

#include "../editor_window.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_READINGS = 0.4f;
    constexpr f32 SMOOTH_MS = 17.5f;
    constexpr f32 PLAYABLE_MS = 34.0f;
    constexpr u32 MOST_EXTRA_PLAYERS = 3;

    TopBar::TopBar(ui::Model& model, EditorWindow& editor, Popups& popups, Preferences& preferences,
                   std::vector<platform::Menu> menus)
        : m_editor(editor), m_popups(popups), m_preferences(preferences), m_menus(std::move(menus)) {
        auto& window = m_editor.window();
        if (window.has_system_menus()) {
            auto system_menus = m_menus;
            for (auto& menu : system_menus)
                menu.items = [items = menu.items] { return Popups::with_icon_files(items()); };
            window.set_menu_bar(std::move(system_menus));
        } else {
            mark_open(-1);
        }
        m_has_own_buttons = !window.has_system_buttons();

        model.show("menus", m_titles);
        model.show("project", m_project);
        model.show("scene", m_scene);
        model.show("is_edited", m_is_edited);
        model.show("state", m_state);
        model.show("players", m_players);
        model.show("has_server", m_has_server);
        model.show("rate", m_rate);
        model.show("frame", m_frame);
        model.show("pace", m_pace);
        model.show("buttons_width", m_buttons_width);
        model.show("has_own_buttons", m_has_own_buttons);
        model.show("is_maximized", m_is_maximized);
        model.show("path", m_path);
        model.show("task", m_task);

        model.show("find_keys", m_find_keys);
        m_find_keys = platform::describe({.key = platform::KeyCode::K, .command = true});

        model.on("find", [this] { m_find(); });
        model.on("play", [this] { m_editor.play(); });
        model.on("pause", [this] { m_editor.pause(); });
        model.on("step", [this] { m_editor.step_frame(); });
        model.on("stop", [this] { m_editor.stop(); });
        model.on("choose_players", [this](Rml::Event& event) {
            auto& button = *event.GetCurrentElement();
            const auto origin = ui::origin_of(button);
            choose_players({origin.x, origin.y + ui::size_of(button).y + 3.0f * ui::scale_of(button)});
        });
        model.on("minimize", [&window] { window.minimize(); });
        model.on("toggle_maximized", [&window] { window.toggle_maximized(); });
        model.on("close", [&window] { window.request_close(); });
        model.on("press_menu", [this](Rml::Event& event, const int menu) {
            if (m_open_menu == menu)
                m_popups.close_all();
            else if (m_popups.can_dismiss_top())
                open(menu, *event.GetCurrentElement());
        });
        model.on("slide_to_menu", [this](Rml::Event& event, const int menu) {
            if (m_open_menu >= 0 && m_open_menu != menu)
                open(menu, *event.GetCurrentElement());
        });
    }

    void TopBar::choose_players(const Vector2& at) {
        std::vector<MenuItem> items;
        for (u32 extra = 0; extra <= MOST_EXTRA_PLAYERS; ++extra)
            items.push_back({.label = extra == 0   ? "Play alone"
                                      : extra == 1 ? "Open 1 more player"
                                                   : fmt::format("Open {} more players", extra),
                             .action = [this, extra] { m_preferences.extra_players = extra; },
                             .checked = m_preferences.extra_players == extra});
        items.emplace_back();
        items.push_back({.label = "Separate server",
                         .action = [this] { m_preferences.has_server = !m_preferences.has_server; },
                         .checked = m_preferences.has_server});
        items.push_back({.label = "They join by themselves",
                         .action = [this] { m_preferences.players_join = !m_preferences.players_join; },
                         .enabled = m_preferences.extra_players > 0 || m_preferences.has_server,
                         .checked = m_preferences.players_join});
        m_popups.open_menu(at, items);
    }

    void TopBar::mark_open(const int menu) {
        m_open_menu = menu;
        std::vector<Title> titles;
        for (const auto& [title, items, is_application] : m_menus)
            titles.push_back({title, is_application, static_cast<int>(titles.size()) == menu});
        m_titles = std::move(titles);
    }

    void TopBar::open(const int menu, Rml::Element& button) {
        m_popups.close_all();
        mark_open(menu);
        const auto origin = ui::origin_of(button);
        m_popups.open_menu({origin.x, origin.y + ui::size_of(button).y + 3.0f * ui::scale_of(button)},
                           m_menus[static_cast<std::size_t>(menu)].items(), [this] { mark_open(-1); });
    }

    bool TopBar::run_shortcut(const platform::KeyEvent& event) const {
        if (event.command_pressed && m_editor.window().has_system_menus())
            return false;
        for (const auto& menu : m_menus) {
            const auto items = menu.items();
            if (const auto* item = platform::find_shortcut(items, event)) {
                item->action();
                return true;
            }
        }
        return false;
    }

    bool TopBar::is_drag_area(const Rml::Element* element) {
        for (; element; element = element->GetParentNode()) {
            if (element->GetId() == "topbar")
                return true;
            if (element->GetId() == "finder" || element->IsClassSet("menu") || element->IsClassSet("tool") ||
                element->IsClassSet("window-button"))
                return false;
        }
        return false;
    }

    void TopBar::on_find(std::function<void()> find) {
        m_find = std::move(find);
    }

    void TopBar::set_task(std::string task) {
        m_task = std::move(task);
    }

    void TopBar::measure(const f32 delta_time) {
        m_time += delta_time;
        ++m_frames;
        if (m_time < SECONDS_BETWEEN_READINGS)
            return;
        const f32 frame_ms = m_time / static_cast<f32>(m_frames) * 1000.0f;
        m_frame = fmt::format("{:.1f} ms", frame_ms);
        m_rate = fmt::format("{:.0f} fps", 1000.0f / frame_ms);
        m_pace = frame_ms > PLAYABLE_MS ? "late" : frame_ms > SMOOTH_MS ? "slow" : "smooth";
        m_time = 0.0f;
        m_frames = 0;
    }

    void TopBar::update(const f32 delta_time) {
        measure(delta_time);
        const auto& window = m_editor.window();
        const auto* project = m_editor.projects().active();
        m_project = project ? project->name() : "Star Engine";
        m_scene = m_editor.opening() ? std::string{} : m_editor.scene_title();
        m_is_edited = m_editor.has_unsaved_changes();
        m_state = m_editor.is_about_to_play() ? "starting" : name_of(m_editor.play_state());
        m_players = static_cast<int>(m_preferences.extra_players) + 1;
        m_has_server = m_preferences.has_server;
        m_buttons_width = window.system_buttons_width();
        m_is_maximized = window.is_maximized();

        std::string trail;
        const auto root = m_editor.scene().root();
        for (auto entity = m_editor.selection().entity(); entity.is_valid() && entity != root; entity = entity.parent())
            trail = " / " + std::string{entity.name()} + trail;
        m_path = m_editor.scene_title() + trail;
    }
} // namespace star::editor
