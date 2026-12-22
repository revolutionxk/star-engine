#include "editor_ui_layer.hpp"

#include <cstdio>
#include <filesystem>
#include <optional>

// clang-format off
#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>
// clang-format on

#include "../core/entity_gizmos.hpp"
#include "../core/icon_registry.hpp"
#include "../editor_window.hpp"
#include "../panels/console_panel.hpp"
#include "../panels/content_browser_panel.hpp"
#include "../panels/game_panel.hpp"
#include "../panels/hierarchy_panel.hpp"
#include "../panels/inspector_panel.hpp"
#include "../panels/metrics_panel.hpp"
#include "../panels/render_settings_panel.hpp"
#include "../panels/scene_panel.hpp"
#include "../theme/editor_theme.hpp"
#include "star/application/application.hpp"
#include "star/imgui/imgui_font_config.hpp"
#include "star/platform/system.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/rendering/renderer.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    EditorUILayer::EditorUILayer(EditorWindow& editor)
        : Layer("EditorUILayer"), m_editor(editor), m_build_dialog(editor) {}

    bool EditorUILayer::initialize() {
        EditorTheme::apply_theme();

        auto& device = m_editor.device();
        m_scene_viewport = std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture);
        m_game_viewport = std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture);

        auto& renderer = m_editor.renderer();
        m_scene_view = renderer.add_view({.viewport = m_scene_viewport.get(),
                                          .camera = &m_editor_cam,
                                          .camera_transform = &m_editor_cam_xf,
                                          .draw_debug = true});
        m_game_view = renderer.add_view({.viewport = m_game_viewport.get()});
        m_picking_pass = renderer.pass<rendering::PickingPass>();

        add_panels();

        auto& events = m_editor.events();
        auto& commands = m_editor.commands();
        events.subscribe<SceneLoaded>([&commands](const SceneLoaded&) { commands.clear(); });
        events.subscribe<PlayStarted>([&commands](const PlayStarted&) { commands.suspend(); });
        events.subscribe<PlayStopped>([&commands](const PlayStopped&) { commands.resume(); });

        m_input_manager.initialize(application::Application::instance().input());
        m_editor_cam_xf.position = Vector3{6.0f, 4.0f, 9.0f};
        m_camera_system.initialize(m_editor_cam_xf);
        m_camera_system.attach(m_input_manager, &m_editor.window());
        return true;
    }

    void EditorUILayer::add_panels() {
        m_panels.add<HierarchyPanel>(m_editor);
        m_panels.add<InspectorPanel>(m_editor);
        m_scene_panel = &m_panels.add<ScenePanel>(m_editor, m_input_manager, *m_scene_viewport, *m_picking_pass);
        m_game_panel = &m_panels.add<GamePanel>();
        m_game_panel->set_viewport(m_game_viewport.get());
        m_panels.add<ConsolePanel>();
        m_panels.add<MetricsPanel>(m_editor.device());
        m_panels.add<ContentBrowserPanel>(m_editor);
        m_panels.add<RenderSettingsPanel>(m_editor);
    }

    void EditorUILayer::shutdown() {
        m_camera_system.detach();

        m_editor.renderer().remove_view(m_scene_view);
        m_editor.renderer().remove_view(m_game_view);

        m_panels.shutdown();
        m_input_manager.shutdown();
        m_scene_viewport.reset();
        m_game_viewport.reset();
    }

    void EditorUILayer::update(const f32 dt) {
        m_panels.update_all(dt);
        m_camera_system.update(dt, m_editor_cam_xf);
        resolve_pending_pick();
    }

    void EditorUILayer::resolve_pending_pick() const {
        if (const auto picked = m_picking_pass->poll())
            m_editor.selection().select(m_editor.scene().world().entity(*picked));
    }

    void EditorUILayer::pre_render(const f32 /*dt*/) {
        auto& debug = m_editor.renderer().debug();
        debug.draw_grid({0.0f, 0.0f, 0.0f}, 100, 1.0f, {0.5f, 0.5f, 0.5f, 0.25f});
        draw_entity_gizmos(m_editor.scene(), debug, m_editor.selection().entity());
    }

    void EditorUILayer::on_imgui_render() {
        ImGuizmo::BeginFrame();
        render_main_menu_bar();
        render_toolbar();
        setup_dockspace();
        m_panels.render_all();
        render_visible_views_only();
        render_import_progress();
        render_notifications();
        render_project_browser();
        m_build_dialog.render();
    }

    void EditorUILayer::render_visible_views_only() const {
        auto& renderer = m_editor.renderer();
        renderer.view(m_scene_view)->enabled = m_scene_panel->is_visible();
        renderer.view(m_game_view)->enabled = m_game_panel->is_visible();
    }

    void EditorUILayer::render_toolbar() const {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        const f32 height = ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.y * 2.0f + 6.0f;

        if (ImGui::BeginViewportSideBar("##EditorToolbar", viewport, ImGuiDir_Up, height,
                                        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
            const PlayState state = m_editor.play_state();
            IconRegistry& icons = m_editor.icons();

            const f32 btn = ImGui::GetFrameHeight() - ImGui::GetStyle().FramePadding.y * 2.0f;
            const ImVec2 size{btn, btn};
            const f32 spacing = ImGui::GetStyle().ItemSpacing.x;
            const f32 total = btn * 2.0f + spacing;
            ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - total) * 0.5f);

            constexpr ImVec4 green{0.42f, 0.82f, 0.5f, 1.0f};
            constexpr ImVec4 amber{0.95f, 0.75f, 0.35f, 1.0f};
            constexpr ImVec4 red{0.9f, 0.45f, 0.42f, 1.0f};
            constexpr ImVec4 transparent{0, 0, 0, 0};

            if (state == PlayState::Playing) {
                if (ImGui::ImageButton("##pause", icons.icon("pause"), size, {0, 0}, {1, 1}, transparent, amber))
                    m_editor.pause();
                ImGui::SetItemTooltip("Pause");
            } else {
                if (ImGui::ImageButton("##play", icons.icon("play"), size, {0, 0}, {1, 1}, transparent, green))
                    m_editor.play();
                ImGui::SetItemTooltip(state == PlayState::Paused ? "Resume" : "Play");
            }

            ImGui::SameLine();

            ImGui::BeginDisabled(state == PlayState::Editing);
            const ImVec4 stop_tint = state == PlayState::Editing ? ImVec4{0.5f, 0.5f, 0.5f, 1.0f} : red;
            if (ImGui::ImageButton("##stop", icons.icon("square"), size, {0, 0}, {1, 1}, transparent, stop_tint)) {
                m_editor.stop();
            }
            ImGui::SetItemTooltip("Stop");
            ImGui::EndDisabled();
        }
        ImGui::End();
    }

    void EditorUILayer::setup_dockspace() {
        static bool dockspace_open = true;
        static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;

        ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                        ImGuiWindowFlags_NoMove;
        window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

        if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
            window_flags |= ImGuiWindowFlags_NoBackground;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("DockSpace", &dockspace_open, window_flags);
        ImGui::PopStyleVar();
        ImGui::PopStyleVar(2);

        if (const auto& io = ImGui::GetIO(); io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
            const ImGuiID dockspace_id = ImGui::GetID("EditorDockSpace");

            if (ImGui::DockBuilderGetNode(dockspace_id) == nullptr || m_rebuild_layout) {
                m_rebuild_layout = false;
                build_default_layout(dockspace_id);
            }

            ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);
        }

        if (!GizmoSystem::is_using() && !ImGui::GetIO().WantTextInput) {
            if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal))
                m_editor.commands().undo();
            if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, ImGuiInputFlags_RouteGlobal) ||
                ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal))
                m_editor.commands().redo();
        }

        ImGui::End();
    }

    void EditorUILayer::build_default_layout(const unsigned dockspace_id) {
        ImGui::DockBuilderRemoveNode(dockspace_id);
        ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->WorkSize);

        ImGuiID center = dockspace_id;
        const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.19f, nullptr, &center);
        const ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.24f, nullptr, &center);
        const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.28f, nullptr, &center);

        ImGui::DockBuilderDockWindow("Hierarchy", left);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Metrics", right);
        ImGui::DockBuilderDockWindow("Scene", center);
        ImGui::DockBuilderDockWindow("Game", center);
        ImGui::DockBuilderDockWindow("Console", bottom);
        ImGui::DockBuilderDockWindow("Content Browser", bottom);
        ImGui::DockBuilderFinish(dockspace_id);
    }

    void EditorUILayer::render_main_menu_bar() {
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Project...")) {
                    m_open_browser_requested = true;
                }
                if (ImGui::MenuItem("Open Project...")) {
                    m_open_browser_requested = true;
                }
                if (ImGui::BeginMenu("Recent Projects", !m_editor.projects().recent().empty())) {
                    std::filesystem::path chosen;
                    for (const auto& root : m_editor.projects().recent())
                        if (ImGui::MenuItem(root.filename().string().c_str()))
                            chosen = root;
                    if (!chosen.empty())
                        m_editor.open_project(chosen);
                    ImGui::EndMenu();
                }
                ImGui::Separator();

                const bool has_project = m_editor.projects().active() != nullptr;
                if (ImGui::MenuItem("New Scene", "Ctrl+N", false, has_project)) {
                    m_editor.new_scene();
                }
                const bool editing = m_editor.play_state() == PlayState::Editing;
                if (ImGui::MenuItem("Save Scene", "Ctrl+S", false, has_project && editing)) {
                    m_editor.save_scene();
                }
                ImGui::Separator();

                if (ImGui::MenuItem("Build Game...", nullptr, false, has_project && editing)) {
                    m_build_dialog.open();
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Exit")) {
                    application::Application::instance().quit();
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Edit")) {
                const std::string undo_text =
                    m_editor.commands().can_undo() ? "Undo " + std::string{m_editor.commands().undo_label()} : "Undo";
                const std::string redo_text =
                    m_editor.commands().can_redo() ? "Redo " + std::string{m_editor.commands().redo_label()} : "Redo";

                if (ImGui::MenuItem(undo_text.c_str(), "CTRL+Z", false, m_editor.commands().can_undo()))
                    m_editor.commands().undo();
                if (ImGui::MenuItem(redo_text.c_str(), "CTRL+Y", false, m_editor.commands().can_redo()))
                    m_editor.commands().redo();
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("View")) {
                for (const auto& panel : m_panels.panels()) {
                    bool is_open = panel->is_open();
                    if (ImGui::MenuItem(panel->name().c_str(), nullptr, &is_open)) {
                        panel->set_open(is_open);
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Reset Layout")) {
                    m_rebuild_layout = true;
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Help")) {
                if (ImGui::MenuItem("About")) {
                    STAR_LOG_INFO(LogCategory::Editor, "About dialog requested");
                }
                ImGui::EndMenu();
            }

            ImGui::EndMainMenuBar();
        }
    }

    void EditorUILayer::render_import_progress() const {
        const auto names = m_editor.imports_in_flight();
        if (names.empty())
            return;

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const ImVec2 pos{viewport->WorkPos.x + viewport->WorkSize.x - 16.0f,
                         viewport->WorkPos.y + viewport->WorkSize.y - 16.0f};
        ImGui::SetNextWindowPos(pos, ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.85f);

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking;

        if (ImGui::Begin("##ImportProgress", nullptr, flags)) {
            const f32 spin = static_cast<f32>(ImGui::GetTime()) * 2.0f;
            constexpr const char* frames = "|/-\\";
            ImGui::Text("%c  Importing %zu model%s", frames[static_cast<int>(spin) % 4], names.size(),
                        names.size() == 1 ? "" : "s");
            ImGui::Separator();
            for (const auto& name : names) {
                ImGui::BulletText("%s", name.c_str());
            }
        }
        ImGui::End();
    }

    void EditorUILayer::render_notifications() const {
        auto& notifications = m_editor.notifications();
        if (notifications.visible().empty())
            return;

        const auto color_of = [](const Severity severity) -> ImVec4 {
            switch (severity) {
                case Severity::Error:
                    return {0.95f, 0.45f, 0.42f, 1.0f};
                case Severity::Warning:
                    return {0.95f, 0.75f, 0.35f, 1.0f};
                case Severity::Info:
                    break;
            }
            return {0.42f, 0.82f, 0.50f, 1.0f};
        };

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos({viewport->WorkPos.x + viewport->WorkSize.x - 16.0f, viewport->WorkPos.y + 48.0f},
                                ImGuiCond_Always, {1.0f, 0.0f});
        ImGui::SetNextWindowSizeConstraints({420.0f, 0.0f}, {420.0f, viewport->WorkSize.y * 0.6f});
        ImGui::SetNextWindowBgAlpha(0.95f);

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNav;
        std::optional<std::size_t> dismissed;
        if (ImGui::Begin("##Notifications", nullptr, flags)) {
            ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
            for (std::size_t i = 0; i < notifications.visible().size(); ++i) {
                const auto& [severity, title, details, time_left] = notifications.visible()[i];
                ImGui::PushID(static_cast<int>(i));
                if (i > 0)
                    ImGui::Separator();
                ImGui::TextColored(color_of(severity), "%s", title.c_str());
                ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
                if (ImGui::SmallButton("x"))
                    dismissed = i;
                for (const auto& detail : details)
                    ImGui::TextWrapped("%s", detail.c_str());
                ImGui::PopID();
            }
        }
        ImGui::End();
        if (dismissed)
            notifications.dismiss(*dismissed);
    }

    void EditorUILayer::render_project_browser() {
        const bool no_project = m_editor.projects().active() == nullptr;

        if ((no_project || m_open_browser_requested) && !ImGui::IsPopupOpen("Project Browser")) {
            ImGui::OpenPopup("Project Browser");
        }
        m_open_browser_requested = false;

        const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(680.0f, 440.0f), ImGuiCond_Appearing);

        bool keep_open = true;
        if (!ImGui::BeginPopupModal("Project Browser", no_project ? nullptr : &keep_open,
                                    ImGuiWindowFlags_NoCollapse)) {
            return;
        }

        if (m_new_project_location[0] == '\0') {
            const std::string def = ProjectManager::default_projects_dir().string();
            std::snprintf(m_new_project_location, sizeof(m_new_project_location), "%s", def.c_str());
        }

        if (ImGui::BeginTabBar("##ProjectTabs")) {
            if (ImGui::BeginTabItem("New Project")) {
                ImGui::Spacing();
                ImGui::InputText("Name", m_new_project_name, sizeof(m_new_project_name));
                ImGui::InputText("Location", m_new_project_location, sizeof(m_new_project_location));
                const std::string preview =
                    (std::filesystem::path(m_new_project_location) / m_new_project_name).string();
                ImGui::TextDisabled("Creates: %s", preview.c_str());
                ImGui::Spacing();

                const bool can_create = m_new_project_name[0] != '\0' && m_new_project_location[0] != '\0';
                ImGui::BeginDisabled(!can_create);
                if (ImGui::Button("Create", ImVec2(120.0f, 0.0f))) {
                    if (m_editor.create_project(m_new_project_location, m_new_project_name)) {
                        m_new_project_name[0] = '\0';
                        ImGui::CloseCurrentPopup();
                    }
                }
                ImGui::EndDisabled();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Open Project")) {
                ImGui::Spacing();
                ImGui::TextUnformatted("Recent");
                ImGui::Separator();

                const auto& recent = m_editor.projects().recent();
                if (recent.empty()) {
                    ImGui::TextDisabled("No recent projects.");
                }
                std::filesystem::path chosen;
                for (const auto& root : recent) {
                    const std::string label = root.filename().string() + "##" + root.string();
                    if (ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_NoAutoClosePopups))
                        chosen = root;
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", root.string().c_str());
                }
                if (!chosen.empty() && m_editor.open_project(chosen))
                    ImGui::CloseCurrentPopup();

                ImGui::Spacing();
                ImGui::TextUnformatted("Open by path");
                ImGui::InputText("##OpenPath", m_open_project_path, sizeof(m_open_project_path));
                ImGui::SameLine();
                if (ImGui::Button("Open")) {
                    if (m_open_project_path[0] != '\0' && m_editor.open_project(m_open_project_path)) {
                        m_open_project_path[0] = '\0';
                        ImGui::CloseCurrentPopup();
                    }
                }
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::EndPopup();
    }

    void EditorUILayer::on_imgui_init() {
        const auto font_path = platform::base_path() / "assets/fonts/Roboto-Medium.ttf";

        if (!std::filesystem::exists(font_path)) {
            STAR_LOG_WARN(LogCategory::Editor, "Roboto font not found, using default font");
            platform::ImGuiFontManager::load_default_font(16.0f);
            return;
        }

        platform::FontConfiguration font_config(font_path, 16.0f);
        font_config.freetype_enabled = true;
        font_config.pixel_snap = true;
        font_config.oversample_h = 3;
        font_config.oversample_v = 1;

        platform::ImGuiFontManager::load_font(font_config);
    }
} // namespace star::editor
