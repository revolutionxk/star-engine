#pragma once

#include <optional>
#include <vector>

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
        void draw(bool can_interact, const rendering::DebugOverlay& gizmos);
        void focus_selection() const;
        [[nodiscard]] f32 move_step() const;

        [[nodiscard]] rendering::ViewMode mode() const noexcept {
            return m_mode;
        }

        [[nodiscard]] bool is_editing_with_mouse() const noexcept {
            return m_sun.is_dragging() || GizmoSystem::is_using() || m_is_shaping;
        }

        [[nodiscard]] GizmoSystem& gizmo() noexcept {
            return m_gizmo;
        }

      private:
        struct Marker {
            ecs::Entity entity;
            ImVec2 place;
        };

        struct Pick {
            bool is_box{false};
            bool adds{false};
            Vector2 low{};
            Vector2 high{};
            std::vector<ecs::Entity> markers;
        };

        [[nodiscard]] bool is_snapping() const;
        [[nodiscard]] f32& step_setting() const;
        void open_steps(const Vector2& at);
        void open_views(const Vector2& at);
        void open_shown(const Vector2& at);
        void open_modes(const Vector2& at);
        [[nodiscard]] std::vector<Marker> draw_markers(const ImVec2& origin, const ImVec2& size) const;
        void select_with_mouse(const std::vector<Marker>& markers, const ImVec2& origin, const ImVec2& size);
        void take_picked();
        [[nodiscard]] bool surrounds_box(const ecs::Entity& entity) const;
        void pick(std::vector<ecs::Entity> entities) const;

        EditorWindow& m_editor;
        rendering::PickingPass& m_picking;
        Popups& m_popups;
        Preferences& m_preferences;
        SceneCamera& m_camera;
        GizmoSystem m_gizmo;
        SunHandle m_sun;
        std::optional<ImVec2> m_pressed_at;
        Pick m_pick;
        bool m_is_shaping{false};
        ui::Value<std::string> m_state;
        ui::Value<int> m_tool{0};
        ui::Value<bool> m_uses_world{true};
        ui::Value<bool> m_has_selection{false};
        ui::Value<std::string> m_step;
        rendering::ViewMode m_mode{rendering::ViewMode::Lit};
        ui::Value<std::string> m_mode_name;
    };
} // namespace star::editor
