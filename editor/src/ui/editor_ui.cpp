#include "editor_ui.hpp"

#include <algorithm>

// clang-format off
#include <imgui.h>
#include <ImGuizmo.h>
// clang-format on
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Factory.h>
#include <spdlog/fmt/fmt.h>

#include "../core/entity_gizmos.hpp"
#include "../editor_window.hpp"
#include "../panels/console_panel.hpp"
#include "../panels/content_panel.hpp"
#include "../panels/game_panel.hpp"
#include "../panels/gpu_panel.hpp"
#include "../panels/graph_panel.hpp"
#include "../panels/hierarchy_panel.hpp"
#include "../panels/inspector_panel.hpp"
#include "../panels/metrics_panel.hpp"
#include "../panels/rendering_panel.hpp"
#include "../panels/scene_panel.hpp"
#include "../studio/studio_pass.hpp"
#include "create_menu.hpp"
#include "layouts.hpp"
#include "star/application/application.hpp"
#include "star/imgui/imgui_render_pass.hpp"
#include "star/navigation/components/navigation_area.hpp"
#include "star/platform/system.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/ui/ui.hpp"
#include "themes.hpp"

namespace star::editor {
    constexpr const char* SHELL = "editor/shell.rml";
    constexpr i32 SHORTCUT_PRIORITY = 10;
    constexpr f32 SECONDS_BETWEEN_SCREEN_CHECKS = 0.5f;
    constexpr f32 COLLIDER_FILL = 0.25f;

    static platform::Input& input() {
        return application::Application::instance().input();
    }

    EditorUi::EditorUi(EditorWindow& editor)
        : Layer("EditorUi"), m_editor(editor), m_preferences(Preferences::load(Preferences::file())) {}

    EditorUi::~EditorUi() = default;

    bool EditorUi::initialize() {
        auto& ui = m_editor.ui();
        const auto assets = platform::base_path() / "assets";
        ui.mount("editor", assets / "ui/editor");
        ui.mount("icons", assets / "icons/lucide");
        Rml::Factory::RegisterElementInstancer("property", &m_properties);

        m_canvas = &ui.create_canvas("editor");
        m_graphics = std::make_unique<application::GraphicsMenu>(ui.game(), m_preferences.graphics);
        apply_preferences();
        m_popups = std::make_unique<Popups>(*m_canvas);
        create_models();
        add_panels();
        m_dock->restore(m_preferences.layout);

        const auto shell = m_canvas->open(SHELL);
        const auto overlay = m_canvas->open("editor/overlay.rml");
        if (!shell || !overlay) {
            STAR_LOG_ERROR(LogCategory::Editor, "{}", describe(shell ? overlay.error() : shell.error()));
            return false;
        }
        (*shell)->Show();
        (*overlay)->Show();
        m_popups->attach(*(*overlay)->GetElementById("popups"));
        m_tooltips = std::make_unique<Tooltips>(*m_canvas, *m_canvas->context().GetRootElement(),
                                                *(*overlay)->GetElementById("tooltip"));
        m_dock->attach(**shell, **overlay);
        m_scene_drag = std::make_unique<SceneDrag>(m_editor, *m_canvas, *m_popups, *m_scene, *m_dock);
        m_scene_drag->attach(*m_canvas->context().GetRootElement(), *(*overlay)->GetElementById("carried"));
        listen();
        return true;
    }

    void EditorUi::create_models() {
        const auto model = [this](const char* name) -> ui::Model& { return m_canvas->create_model(name); };
        m_colors = std::make_unique<ColorPicker>(*m_canvas, *m_popups);
        m_top_bar = std::make_unique<TopBar>(model("shell"), m_editor, *m_popups, m_preferences, menus());
        m_toasts = std::make_unique<Toasts>(model("toasts"), m_editor.notifications());
        m_projects = std::make_unique<ProjectSheet>(model("projects"), m_editor, *m_popups);
        m_build = std::make_unique<BuildSheet>(model("build"), m_editor, *m_popups);
        m_opening = std::make_unique<OpeningSheet>(model("opening"), m_editor, *m_popups);
        m_palette = std::make_unique<Palette>(model("palette"), m_editor, *m_popups, menus());
        m_scripts = std::make_unique<ScriptSheet>(model("script"), m_editor, *m_popups);
        m_import = std::make_unique<ImportSheet>(model("import"), m_editor, *m_popups);
        m_thumbnails = std::make_unique<Thumbnails>(m_editor);
        m_references = std::make_unique<ReferencePicker>(model("references"), m_editor, *m_popups, *m_thumbnails);
        m_top_bar->on_find([this] { m_palette->open(); });
        m_dock = std::make_unique<Dock>(m_editor.ui(), *m_canvas, *m_popups);
    }

    void EditorUi::add_panels() {
        auto& device = m_editor.device();
        auto& renderer = m_editor.renderer();
        m_picking = renderer.pass<rendering::PickingPass>();
        const FieldTools tools{m_properties, *m_popups, *m_colors, m_references.get()};

        m_dock->add<HierarchyPanel>(m_editor, *m_popups);
        m_scene = &m_dock->add<ScenePanel>(m_editor, *m_picking, *m_popups, m_preferences, m_camera);
        m_game = &m_dock->add<GamePanel>(device);
        m_content = &m_dock->add<ContentPanel>(m_editor, *m_popups, *m_scripts, *m_thumbnails);
        m_dock->add<ConsolePanel>(*m_popups);
        m_inspector = &m_dock->add<InspectorPanel>(m_editor, tools, *m_scripts);
        m_dock->add<RenderingPanel>(m_editor, tools);
        m_dock->add<MetricsPanel>(m_editor);
        m_dock->add<GpuPanel>(m_editor);
        m_graph = &m_dock->add<GraphPanel>(m_editor, tools);

        m_scene_view = renderer.add_view({.viewport = &m_scene->viewport(),
                                          .camera = &m_camera.lens(),
                                          .camera_transform = &m_camera.transform(),
                                          .draw_debug = true});
        m_game_view = renderer.add_view({.viewport = &m_game->viewport()});
        m_editor.ui().game().show_on(&m_game->viewport());
        renderer.add_pass(std::make_unique<StudioPass>([this](const rendering::RenderContext& ctx) {
            m_thumbnails->draw(ctx);
            m_inspector->draw(ctx);
            m_import->draw(ctx);
        }));
    }

    void EditorUi::listen() {
        auto& events = m_editor.events();
        auto& commands = m_editor.commands();
        events.subscribe<SceneLoaded>([this, &commands](const SceneLoaded&) {
            commands.clear();
            commands.mark_saved();
            m_scene_drag->cancel();
            m_camera.start_at_main_camera(m_editor.scene().world());
        });
        events.subscribe<PlayStarted>([this, &commands](const PlayStarted&) {
            commands.suspend();
            focus_game();
        });
        events.subscribe<PlayStopped>([this, &commands](const PlayStopped&) {
            commands.resume();
            unfocus_game();
        });

        events.subscribe<GraphOpened>([this](const GraphOpened& opened) {
            m_graph->open(opened.asset);
            m_dock->show(*m_graph);
        });

        events.subscribe<AssetShown>([this](const AssetShown&) { m_dock->show(*m_content); });
        events.subscribe<ModelOffered>([this](const ModelOffered& offered) { m_import->open(offered.file); });

        m_shortcut_listener = input().add_key_listener(
            [this](const platform::KeyEvent& event) { return on_shortcut(event); }, SHORTCUT_PRIORITY);
        m_click_listener = input().add_mouse_button_listener(
            [this](const platform::MouseButtonEvent& event) {
                if (event.action != platform::InputAction::Press || m_is_mouse_locked)
                    return false;
                const bool is_over_view = can_use_viewport(mouse_pixel());
                m_is_scene_focused = is_over_view && m_scene->contains(mouse_pixel());
                m_is_game_focused = is_over_view && m_game->contains(mouse_pixel());
                return false;
            },
            SHORTCUT_PRIORITY);

        m_editor.window().set_drag_test([this](const Vector2& point) {
            return !m_popups->is_open() &&
                   TopBar::is_drag_area(m_canvas->context().GetElementAtPoint({point.x, point.y}));
        });

        m_input.initialize(input());
        m_camera.attach(m_input, m_editor.window());
    }

    void EditorUi::shutdown() {
        m_graphics.reset();
        m_editor.window().set_drag_test({});
        m_settings.reset();
        m_scene_drag.reset();
        if (m_dock) {
            m_preferences.layout = m_dock->layout();
            m_preferences.save(Preferences::file());
            m_dock->close_windows();
        }
        m_camera.detach();
        input().remove_key_listener(m_shortcut_listener);
        input().remove_mouse_button_listener(m_click_listener);
        m_input.shutdown();

        m_editor.renderer().remove_pass("Studio");
        m_editor.renderer().remove_view(m_scene_view);
        m_editor.renderer().remove_view(m_game_view);
        auto& ui = m_editor.ui();
        ui.game().show_on(nullptr);
        if (m_canvas)
            ui.destroy_canvas(*std::exchange(m_canvas, nullptr));
        m_dock.reset();
        m_references.reset();
        m_import.reset();
        m_thumbnails.reset();
    }

    Panel* EditorUi::focused_panel() const {
        return m_is_scene_focused || m_is_game_focused ? nullptr : m_dock->focused();
    }

    EditTools EditorUi::edit_tools() const {
        if (auto* panel = focused_panel())
            if (auto tools = panel->edit_tools())
                return std::move(*tools);
        auto& commands = m_editor.commands();
        return {.undo = [&commands] { commands.undo(); },
                .redo = [&commands] { commands.redo(); },
                .duplicate = [this] { m_editor.duplicate_selection(); },
                .remove = [this] { m_editor.delete_selection(); },
                .undo_label = commands.can_undo() ? "Undo " + std::string{commands.undo_label()} : "Undo",
                .redo_label = commands.can_redo() ? "Redo " + std::string{commands.redo_label()} : "Redo",
                .can_undo = commands.can_undo(),
                .can_redo = commands.can_redo(),
                .has_selection = m_editor.selection().entity().is_valid()};
    }

    Vector2 EditorUi::mouse_pixel() const {
        return input().mouse_position() * m_editor.window().pixel_density();
    }

    bool EditorUi::can_use_viewport(const Vector2& mouse) const {
        return !m_popups->is_open() && !m_canvas->context().IsMouseInteracting() &&
               (m_scene->contains(mouse) || m_game->contains(mouse));
    }

    void EditorUi::follow_focus() {
        const auto mouse = mouse_pixel();
        const bool over_scene = m_scene->contains(mouse) && can_use_viewport(mouse);
        m_input.set_viewport_hovered(over_scene && !GizmoSystem::is_over());
        m_input.set_viewport_focused(m_scene->is_visible() && (m_is_scene_focused || m_input.is_mouse_captured()) &&
                                     !m_scene->is_editing_with_mouse() && !m_editor.ui().is_using_keyboard());
        m_canvas->accept_input(!m_input.is_mouse_captured() && !m_is_mouse_locked);
        m_camera.move_to(*m_canvas->screen_at(m_scene->area().position).window);
    }

    void EditorUi::update(const f32 delta_time) {
        if (m_settings && !m_settings->is_open()) {
            m_settings.reset();
            m_preferences.save(Preferences::file());
        }
        if (m_settings)
            m_settings->update();
        apply_preferences();
        m_editor.guests().expect({.count = m_preferences.extra_players,
                                  .join = m_preferences.players_join,
                                  .has_server = m_preferences.has_server});
        follow_focus();
        m_popups->update();
        m_tooltips->update(delta_time);
        m_projects->update();
        m_build->update();
        m_opening->update(delta_time);
        m_import->update(delta_time);
        m_references->update();
        m_thumbnails->update(delta_time);
        m_palette->update();
        if (const auto folder = m_editor.take_project_folder())
            m_projects->set_folder(*folder);
        m_top_bar->set_task(work_going_on());
        m_top_bar->update(delta_time);
        m_toasts->update(delta_time);
        using platform::KeyCode;
        m_dock->float_dragged(input().is_key_pressed(KeyCode::LeftShift) ||
                              input().is_key_pressed(KeyCode::RightShift));
        m_dock->update(delta_time);
        m_scene_drag->update(input().is_mouse_button_pressed(platform::MouseButton::Left));
        update_game_screens(delta_time);
        share_input();

        m_camera.update(delta_time, m_preferences);
        m_editor.set_creation_point(m_camera.point_ahead());

        auto& renderer = m_editor.renderer();
        renderer.view(m_scene_view)->enabled = m_scene->is_visible();
        renderer.view(m_game_view)->enabled = m_game->is_visible();
    }

    std::string EditorUi::work_going_on() {
        const auto counted = [](const std::string_view verb, const std::size_t count, const std::string_view thing) {
            return fmt::format("{} {} {}{}", verb, count, thing, count == 1 ? "" : "s");
        };
        if (m_editor.entity_request().is_open())
            return "Click an entity in the scene or in the hierarchy, or press Escape";
        if (auto building = m_build->status(); !building.empty())
            return building;
        if (const auto models = m_editor.imports_in_flight().size(); models > 0)
            return counted("Importing", models, "model");
        if (m_editor.code().is_compiling())
            return "Compiling the scripts";
        if (m_editor.simulation().is_waiting_for_host())
            return "Waiting for the server";
        if (const auto shaders = m_editor.resources().shaders_on_the_way().size(); shaders > 0)
            return counted("Compiling", shaders, "shader");
        return {};
    }

    void EditorUi::focus_game() {
        m_showed_scene = m_scene->is_visible();
        m_dock->show(*m_game);
        m_is_scene_focused = false;
        m_is_game_focused = true;
    }

    void EditorUi::unfocus_game() {
        m_is_game_focused = false;
        if (m_showed_scene && !m_scene->is_visible())
            m_dock->show(*m_scene);
    }

    void EditorUi::share_input() {
        auto& game = m_editor.simulation();
        const bool is_listening = m_is_game_focused && m_game->is_visible() && !m_popups->is_open() &&
                                  m_editor.play_state() == PlayState::Playing && !m_editor.ui().is_using_keyboard();
        game.listen_to({.source = is_listening ? &input() : nullptr,
                        .origin = m_game->area().position / m_editor.window().pixel_density(),
                        .size = m_game->area().size / m_editor.window().pixel_density()});
        if (const bool is_locked = is_listening && game.locks_mouse();
            std::exchange(m_is_mouse_locked, is_locked) != is_locked)
            m_editor.window().set_relative_mouse_mode(is_locked);
    }

    void EditorUi::update_game_screens(const f32 delta_time) {
        auto& game = m_editor.ui().game();
        game.place_at(m_game->area().position);
        game.accept_input(m_editor.play_state() == PlayState::Playing && can_use_viewport(mouse_pixel()));

        m_since_screens_checked += delta_time;
        const auto* project = m_editor.projects().active();
        if (!project || m_since_screens_checked < SECONDS_BETWEEN_SCREEN_CHECKS)
            return;
        m_since_screens_checked = 0.0f;

        std::filesystem::file_time_type newest{};
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it{project->root() / project::layout::UI, ec}, end;
             !ec && it != end; it.increment(ec))
            newest = std::max(newest, it->last_write_time(ec));
        if (newest == m_screens_changed)
            return;
        m_screens_changed = newest;
        game.reload();
    }

    void EditorUi::draw_navigation(const f32 delta_time) {
        const auto selected = m_editor.selection().entities();
        const bool is_shown =
            m_preferences.show_navigation || std::ranges::any_of(selected, [](const ecs::Entity& entity) {
                return entity.has<components::NavigationArea>();
            });
        const bool is_editing = m_editor.play_state() == PlayState::Editing;
        if (!is_shown || !is_editing)
            m_navigation_view.forget();
        if (!is_shown)
            return;
        auto& debug = m_editor.renderer().overlays();
        debug.use_layer(rendering::DebugLayer::InScene);
        if (is_editing) {
            m_navigation_view.follow(m_editor.scene(), m_editor.resources(), delta_time);
            m_navigation_view.draw(debug);
        } else {
            m_navigation_view.draw(m_editor.simulation().navigation(), debug);
            runtime::NavigationView::draw_paths(m_editor.scene().world(), m_editor.simulation().navigation(), debug);
        }
    }

    void EditorUi::pre_render(const f32 delta_time) {
        std::vector<platform::ImGuiScreen> sides;
        for (const auto* side : m_canvas->sides()) {
            const auto screen = side->screen();
            const f32 density = m_editor.window().pixel_density();
            sides.push_back({.origin = screen.origin / density,
                             .size = screen.size / density,
                             .scale = screen.scale * density,
                             .framebuffer = side->framebuffer()});
        }
        m_editor.renderer().pass<rendering::ImGuiRenderPass>()->show_on(std::move(sides));

        m_editor.renderer().view(m_scene_view)->mode = m_scene->mode();
        auto& debug = m_editor.renderer().debug();
        if (m_preferences.show_grid)
            debug.draw_grid({});
        const auto& selection = m_editor.selection();
        auto& overlays = m_editor.renderer().overlays();
        m_editor.simulation().overlay().draw(overlays);
        if (m_preferences.show_colliders) {
            overlays.use_layer(rendering::DebugLayer::SeenThrough);
            overlays.use_fill(COLLIDER_FILL);
            m_collider_view.draw_all(m_editor.scene().world(), m_editor.resources(), overlays);
            overlays.use_fill(0.0f);
        } else {
            debug.use_layer(rendering::DebugLayer::SeenThrough);
            for (const auto& entity : selection.entities())
                m_collider_view.draw(entity, m_editor.resources(), debug);
            debug.use_layer(rendering::DebugLayer::InScene);
        }
        m_gizmos.clear();
        if (m_preferences.show_outlines) {
            draw_entity_gizmos(selection, m_editor.resources(), m_scene->viewport().camera_position(), debug);
            if (auto* scripts = m_editor.code().scripts())
                m_gizmos = m_editor.simulation().gizmos_of(selection.entities(), m_editor.scene(), m_editor.resources(),
                                                           *scripts);
            m_gizmos.draw(debug);
        }
        m_editor.terrain_brush().draw(selection.entity(), m_editor.resources(), debug);
        draw_selected_bounds(selection, m_editor.resources(), debug);
        draw_navigation(delta_time);
    }

    void EditorUi::on_imgui_init() {
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange;
    }

    void EditorUi::on_imgui_render() {
        ImGuizmo::BeginFrame();
        const auto empty = m_canvas->document(SHELL)->GetElementById("workspace")->GetComputedValues().color();
        ImGui::GetBackgroundDrawList()->AddRectFilled({}, ImGui::GetIO().DisplaySize,
                                                      IM_COL32(empty.red, empty.green, empty.blue, 255));
        const f32 density = m_editor.window().pixel_density();
        const auto show = [&](const ViewportPanel& panel, const auto& draw) {
            const auto area = panel.area().scaled(1.0f / density);
            if (!panel.is_visible() || area.size.x <= 0.0f || area.size.y <= 0.0f)
                return;
            ImGui::SetNextWindowPos({area.position.x, area.position.y});
            ImGui::SetNextWindowSize({area.size.x, area.size.y});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            ImGui::Begin(panel.title().c_str(), nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav);
            draw();
            ImGui::End();
            ImGui::PopStyleVar(2);
        };
        show(*m_scene, [this] { m_scene->draw(can_use_viewport(mouse_pixel()), m_gizmos); });
        show(*m_game, [this] { m_game->draw(m_editor.simulation().overlay()); });
    }

    bool EditorUi::on_shortcut(const platform::KeyEvent& event) {
        using platform::KeyCode;
        if (event.action != platform::InputAction::Press)
            return false;
        if (event.key == KeyCode::Escape && m_dock->is_dragging()) {
            m_dock->cancel_drag();
            return true;
        }
        if (event.key == KeyCode::Escape && m_editor.entity_request().is_open()) {
            m_editor.entity_request().cancel();
            return true;
        }
        if (m_scene_drag->is_active()) {
            if (event.key == KeyCode::Escape)
                m_scene_drag->cancel();
            return true;
        }
        if (event.key == KeyCode::Escape && m_popups->is_open()) {
            if (m_popups->can_dismiss_top())
                m_popups->close_top();
            return true;
        }
        if (m_scene->is_editing_with_mouse() || m_input.is_mouse_captured() || m_popups->is_open())
            return false;
        if (m_is_game_focused && m_editor.play_state() == PlayState::Playing && !event.command_pressed &&
            event.key != KeyCode::F5) {
            m_is_game_focused = event.key != KeyCode::Escape || !m_is_mouse_locked;
            return false;
        }
        if (m_top_bar->run_shortcut(event))
            return true;

        if (auto* panel = focused_panel();
            panel && !event.command_pressed && !m_editor.ui().is_using_keyboard() && panel->press(event.key))
            return true;

        switch (event.command_pressed ? KeyCode::Unknown : event.key) {
            case KeyCode::W:
                m_scene->gizmo().set_operation(GizmoSystem::Operation::Translate);
                break;
            case KeyCode::E:
                m_scene->gizmo().set_operation(GizmoSystem::Operation::Rotate);
                break;
            case KeyCode::R:
                m_scene->gizmo().set_operation(GizmoSystem::Operation::Scale);
                break;
            case KeyCode::F:
                m_scene->focus_selection();
                break;
            case KeyCode::Backspace:
                edit_tools().remove();
                break;
            default:
                break;
        }
        return false;
    }

    void EditorUi::reload() {
        auto& context = m_canvas->context();
        for (int i = 0; i < context.GetNumDocuments(); ++i)
            context.GetDocument(i)->ReloadStyleSheet();
        m_dock->reload();
    }

    void EditorUi::open_settings(const std::string& page) {
        if (!m_settings)
            m_settings = std::make_unique<SettingsWindow>(m_editor, m_preferences, m_properties, menus());
        if (!page.empty())
            m_settings->go_to(page);
        m_settings->focus();
    }

    void EditorUi::apply_preferences() {
        m_canvas->set_zoom(m_preferences.zoom);
        m_graphics->update();
        m_editor.use(m_preferences.graphics);

        const bool follows_system = m_preferences.theme == SYSTEM_THEME;
        const std::string theme = !follows_system                    ? m_preferences.theme
                                  : platform::prefers_light_colors() ? LIGHT_THEME
                                                                     : DARK_THEME;
        const bool is_still = m_preferences.reduce_motion || platform::prefers_reduced_motion();
        const auto dress = [&](const ui::Canvas& canvas) {
            for (const auto& [id, label] : THEMES)
                canvas.context().ActivateTheme(id, id == theme);
            canvas.context().ActivateTheme(STILL_THEME, is_still);
        };
        dress(*m_canvas);
        if (m_settings)
            dress(m_settings->canvas());
        platform::set_appearance(follows_system         ? platform::Appearance::System
                                 : theme == LIGHT_THEME ? platform::Appearance::Light
                                                        : platform::Appearance::Dark);
    }

    std::vector<platform::Menu> EditorUi::menus() {
        return {
            {.title = "Star Engine", .items = [this] { return application_menu(); }, .is_application = true},
            {.title = "File", .items = [this] { return file_menu(); }},
            {.title = "Edit", .items = [this] { return edit_menu(); }},
            {.title = "Create", .items = [this] { return create_menu(m_editor, m_editor.scene().root()); }},
            {.title = "View", .items = [this] { return view_menu(); }},
            {.title = "Help", .items = [this] { return help_menu(); }},
        };
    }

    std::vector<MenuItem> EditorUi::application_menu() {
        return {{.label = "Settings...",
                 .action = [this] { open_settings(); },
                 .shortcut = {.key = platform::KeyCode::Comma, .command = true},
                 .icon = "settings"}};
    }

    std::vector<MenuItem> EditorUi::file_menu() {
        using platform::KeyCode;
        const bool has_project = m_editor.projects().active() != nullptr;
        const bool is_editing = has_project && m_editor.play_state() == PlayState::Editing;
        std::vector<MenuItem> recent;
        for (const auto& root : m_editor.projects().recent())
            recent.push_back(
                {.label = root.filename().string(), .action = [this, root] { m_editor.open_project(root); }});

        std::vector<MenuItem> items{
            {.label = "New scene",
             .action = [this] { m_editor.new_scene(); },
             .shortcut = {.key = KeyCode::N, .command = true},
             .icon = "file",
             .enabled = has_project},
            {.label = "Open scene...",
             .action = [this] { m_editor.open_file_dialog(FileRequest::Scene); },
             .shortcut = {.key = KeyCode::O, .command = true},
             .icon = "clapperboard",
             .enabled = has_project},
            {.label = "Save scene",
             .action = [this] { m_editor.save_scene(); },
             .shortcut = {.key = KeyCode::S, .command = true},
             .icon = "save",
             .enabled = is_editing && !m_scene_drag->is_active()},
            {},
            {.label = "Projects...", .action = [this] { m_projects->open(); }, .icon = "folder-open"},
            {.label = "Open recent", .enabled = !recent.empty(), .items = std::move(recent)},
            {},
            {.label = "Import a model...",
             .action = [this] { m_editor.open_file_dialog(FileRequest::Model); },
             .shortcut = {.key = KeyCode::I, .command = true},
             .icon = "download",
             .enabled = has_project},
            {.label = "Open the C# project",
             .action = [this] { m_editor.code().edit(); },
             .icon = "file-code",
             .enabled = has_project},
            {.label = "Build the game...",
             .action = [this] { m_build->open(); },
             .shortcut = {.key = KeyCode::B, .command = true},
             .icon = "package",
             .enabled = is_editing},
        };
        if (!m_editor.window().has_system_menus()) {
            items.emplace_back();
            items.push_back({.label = "Quit",
                             .action = [this] { m_editor.window().request_close(); },
                             .shortcut = {.key = KeyCode::Q, .command = true},
                             .icon = "x"});
        }
        return items;
    }

    std::vector<MenuItem> EditorUi::edit_menu() {
        using platform::KeyCode;
        const auto tools = edit_tools();
        return {
            {.label = tools.undo_label,
             .action = tools.undo,
             .shortcut = {.key = KeyCode::Z, .command = true},
             .icon = "undo-2",
             .enabled = tools.can_undo},
            {.label = tools.redo_label,
             .action = tools.redo,
             .shortcut = {.key = KeyCode::Z, .command = true, .shift = true},
             .icon = "redo-2",
             .enabled = tools.can_redo},
            {},
            {.label = "Duplicate",
             .action = tools.duplicate,
             .shortcut = {.key = KeyCode::D, .command = true},
             .icon = "copy",
             .enabled = tools.has_selection},
            {.label = "Delete",
             .action = tools.remove,
             .shortcut = {.key = KeyCode::Delete},
             .icon = "trash-2",
             .enabled = tools.has_selection},
            {},
            {.label = "Find anything...",
             .action = [this] { m_palette->open(); },
             .shortcut = {.key = KeyCode::K, .command = true},
             .icon = "search"},
        };
    }

    std::vector<MenuItem> EditorUi::frame_rate_menu() {
        auto& graphics = m_preferences.graphics;
        const auto entry = [&graphics](std::string label, const bool vsync, const bool limits, const u32 most) {
            const bool is_used =
                graphics.limits_frames == limits && (limits ? graphics.most_frames == most : graphics.vsync == vsync);
            return MenuItem{.label = std::move(label),
                            .action =
                                [&graphics, vsync, limits, most] {
                                    graphics.vsync = vsync;
                                    graphics.limits_frames = limits;
                                    if (limits)
                                        graphics.most_frames = most;
                                },
                            .checked = is_used};
        };
        std::vector<MenuItem> items{
            entry("Follow the screen", true, false, 0), entry("Unlimited", false, false, 0), {}};
        for (const u32 most : {15u, 30u, 60u, 120u, 240u})
            items.push_back(entry(fmt::format("{} fps", most), false, true, most));
        items.emplace_back();
        items.push_back({.label = "Another value...", .action = [this] { open_settings("graphics"); }});
        return items;
    }

    std::vector<MenuItem> EditorUi::view_menu() {
        std::vector<MenuItem> items;
        for (const auto* panel : m_dock->panels()) {
            const bool is_open = m_dock->is_open(*panel);
            items.push_back(
                {.label = panel->title(),
                 .action = [this, panel, is_open] { is_open ? m_dock->close(*panel) : m_dock->show(*panel); },
                 .checked = is_open});
        }
        items.emplace_back();
        std::vector<MenuItem> arrangements;
        for (const auto& [name, icon, tree] : layouts())
            arrangements.push_back({.label = name, .action = [this, &tree] { m_dock->use(tree); }, .icon = icon});
        arrangements.emplace_back();
        arrangements.push_back({.label = "My layout",
                                .action = [this] { m_dock->restore(m_preferences.own_layout); },
                                .icon = "house",
                                .enabled = !m_preferences.own_layout.is_null()});
        arrangements.push_back({.label = "Save this as my layout",
                                .action =
                                    [this] {
                                        m_preferences.own_layout = m_dock->layout();
                                        m_preferences.save(Preferences::file());
                                        m_editor.notifications().info("Saved your layout");
                                    },
                                .icon = "save"});
        items.push_back({.label = "Layout", .icon = "panels-top-left", .items = std::move(arrangements)});
        items.push_back({.label = "Frame rate", .icon = "gauge", .items = frame_rate_menu()});
        items.push_back({.label = "Maximize the panel under the mouse",
                         .action =
                             [this] {
                                 if (const auto* panel = m_dock->panel_at(mouse_pixel()))
                                     m_dock->toggle_maximized(*panel);
                             },
                         .shortcut = {.key = platform::KeyCode::Space, .shift = true},
                         .icon = "maximize-2"});
        items.push_back({.label = "Capture a frame",
                         .action = [this] { m_editor.capture_frame(); },
                         .icon = "aperture",
                         .enabled = m_editor.projects().active() != nullptr});
        items.push_back({.label = "Reload the interface",
                         .action = [this] { reload(); },
                         .shortcut = {.key = platform::KeyCode::F5}});
        return items;
    }

    std::vector<MenuItem> EditorUi::help_menu() {
        return {
            {.label = "Hold the right button and use W A S D Q E to fly", .enabled = false},
            {.label = "Hold Alt and drag to orbit", .enabled = false},
            {.label = "Drag a number sideways to change it, or click it to type", .enabled = false},
            {.label = "Drag a tab anywhere to dock its panel, or out of the window to float it", .enabled = false},
        };
    }
} // namespace star::editor
