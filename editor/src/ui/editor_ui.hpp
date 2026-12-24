#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include "../core/editor_input_manager.hpp"
#include "../core/preferences.hpp"
#include "../core/scene_camera.hpp"
#include "../studio/thumbnails.hpp"
#include "build_sheet.hpp"
#include "color_picker.hpp"
#include "dock.hpp"
#include "import_sheet.hpp"
#include "opening_sheet.hpp"
#include "palette.hpp"
#include "popups.hpp"
#include "project_sheet.hpp"
#include "properties.hpp"
#include "reference_picker.hpp"
#include "scene_drag.hpp"
#include "script_sheet.hpp"
#include "settings_window.hpp"
#include "star/application/graphics_menu.hpp"
#include "star/application/layer.hpp"
#include "star/rendering/debug_overlay.hpp"
#include "star/rendering/render_view.hpp"
#include "star/runtime/collider_view.hpp"
#include "star/runtime/navigation_view.hpp"
#include "toasts.hpp"
#include "tooltips.hpp"
#include "top_bar.hpp"

namespace star::rendering {
    class PickingPass;
} // namespace star::rendering

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::editor {
    class ContentPanel;
    class EditorWindow;
    class GamePanel;
    class GraphPanel;
    class InspectorPanel;
    class ScenePanel;

    class EditorUi final : public application::Layer {
      public:
        explicit EditorUi(EditorWindow& editor);
        ~EditorUi() override;

        EditorUi(const EditorUi&) = delete;
        EditorUi& operator=(const EditorUi&) = delete;

        bool initialize() override;
        void shutdown() override;
        void update(f32 delta_time) override;
        void pre_render(f32 delta_time) override;
        void on_imgui_render() override;
        void on_imgui_init() override;

      private:
        void create_models();
        void add_panels();
        void listen();
        void reload();
        bool on_shortcut(const platform::KeyEvent& event);
        void follow_focus();
        void update_game_screens(f32 delta_time);
        [[nodiscard]] std::string work_going_on();
        void focus_game();
        void unfocus_game();
        void share_input();
        void apply_preferences();
        void draw_navigation(f32 delta_time);
        void open_settings(const std::string& page = {});

        [[nodiscard]] std::vector<platform::Menu> menus();
        [[nodiscard]] std::vector<MenuItem> application_menu();
        [[nodiscard]] std::vector<MenuItem> file_menu();
        [[nodiscard]] std::vector<MenuItem> edit_menu();
        [[nodiscard]] std::vector<MenuItem> view_menu();
        [[nodiscard]] std::vector<MenuItem> frame_rate_menu();
        [[nodiscard]] std::vector<MenuItem> help_menu();
        [[nodiscard]] Panel* focused_panel() const;
        [[nodiscard]] EditTools edit_tools() const;
        [[nodiscard]] Vector2 mouse_pixel() const;
        [[nodiscard]] bool can_use_viewport(const Vector2& mouse) const;

        EditorWindow& m_editor;
        ui::Canvas* m_canvas{nullptr};
        Preferences m_preferences;

        PropertyInstancer m_properties;
        std::unique_ptr<Popups> m_popups;
        std::unique_ptr<ColorPicker> m_colors;
        std::unique_ptr<Tooltips> m_tooltips;
        std::unique_ptr<TopBar> m_top_bar;
        std::unique_ptr<Toasts> m_toasts;
        std::unique_ptr<Dock> m_dock;
        std::unique_ptr<SceneDrag> m_scene_drag;
        std::unique_ptr<ProjectSheet> m_projects;
        std::unique_ptr<BuildSheet> m_build;
        std::unique_ptr<OpeningSheet> m_opening;
        std::unique_ptr<ScriptSheet> m_scripts;
        std::unique_ptr<ImportSheet> m_import;
        std::unique_ptr<ReferencePicker> m_references;
        std::unique_ptr<Thumbnails> m_thumbnails;
        std::unique_ptr<Palette> m_palette;
        std::unique_ptr<application::GraphicsMenu> m_graphics;
        std::unique_ptr<SettingsWindow> m_settings;
        ScenePanel* m_scene{nullptr};
        GamePanel* m_game{nullptr};
        GraphPanel* m_graph{nullptr};
        InspectorPanel* m_inspector{nullptr};
        ContentPanel* m_content{nullptr};

        SceneCamera m_camera;
        rendering::ViewId m_scene_view{rendering::INVALID_VIEW};
        rendering::ViewId m_game_view{rendering::INVALID_VIEW};
        rendering::PickingPass* m_picking{nullptr};
        EditorInputManager m_input;
        EventListenerHandle m_shortcut_listener;
        EventListenerHandle m_click_listener;
        bool m_is_game_focused{false};
        bool m_is_mouse_locked{false};
        bool m_showed_scene{false};
        bool m_is_scene_focused{false};

        std::filesystem::file_time_type m_screens_changed{};
        f32 m_since_screens_checked{0.0f};
        runtime::ColliderView m_collider_view;
        runtime::NavigationView m_navigation_view;
        rendering::DebugOverlay m_gizmos;
    };
} // namespace star::editor
