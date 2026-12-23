#pragma once

#include "../core/gizmo_system.hpp"
#include "../core/sun_handle.hpp"
#include "star/ui/model.hpp"
#include "viewport_panel.hpp"

namespace star::rendering {
    class PickingPass;
} // namespace star::rendering

namespace star::editor {
    class EditorWindow;
    class Popups;
    class SceneCamera;
    struct Preferences;

    class ScenePanel final : public ViewportPanel {
      public:
        ScenePanel(EditorWindow& editor, rendering::PickingPass& picking, Popups& popups, Preferences& preferences,
                   SceneCamera& camera);

        [[nodiscard]] std::string view() const override {
            return "scene";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;
        void draw(bool can_interact);
        void focus_selection() const;
        [[nodiscard]] f32 move_step() const;

        [[nodiscard]] rendering::ViewMode mode() const noexcept {
            return m_mode;
        }

        [[nodiscard]] bool is_editing_with_mouse() const noexcept {
            return m_sun.is_dragging() || GizmoSystem::is_using();
        }

        [[nodiscard]] GizmoSystem& gizmo() noexcept {
            return m_gizmo;
        }

      private:
        [[nodiscard]] bool is_snapping() const;
        [[nodiscard]] f32& step_setting() const;
        void open_steps(const Vector2& at);
        void open_views(const Vector2& at);
        void open_shown(const Vector2& at);
        void open_modes(const Vector2& at);
        [[nodiscard]] ecs::Entity draw_markers() const;
        void pick_under_mouse() const;

        EditorWindow& m_editor;
        rendering::PickingPass& m_picking;
        Popups& m_popups;
        Preferences& m_preferences;
        SceneCamera& m_camera;
        GizmoSystem m_gizmo;
        SunHandle m_sun;
        ui::Value<std::string> m_state;
        ui::Value<int> m_tool{0};
        ui::Value<bool> m_uses_world{true};
        ui::Value<bool> m_has_selection{false};
        ui::Value<std::string> m_step;
        rendering::ViewMode m_mode{rendering::ViewMode::Lit};
        ui::Value<std::string> m_mode_name;
    };
} // namespace star::editor
