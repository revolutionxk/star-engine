#pragma once

#include <optional>
#include <unordered_set>

#include "editor_input_manager.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/platform/window.hpp"

namespace star::editor {
    class ViewportCameraSystem {
      public:
        f32 move_speed = 5.0f;
        f32 look_sensitivity = 0.003f;
        f32 pan_sensitivity = 0.01f;
        f32 zoom_speed = 0.5f;
        f32 speed_boost = 3.0f;

        ~ViewportCameraSystem();

        void initialize(const components::Transform& transform);
        void attach(EditorInputManager& input, platform::Window* window = nullptr);
        void detach();
        void move_to(platform::Window& window);
        void update(f32 dt, components::Transform& transform);
        void fly_to(const Vector3& position, const Quaternion& rotation);

      private:
        enum class Mode {
            Idle,
            Fly,
            Orbit,
            Pan
        };

        static constexpr f32 MAX_PITCH = 1.553f;

        void approach_goal(f32 dt, components::Transform& transform);
        void on_key(const platform::KeyEvent& e);
        void on_mouse_button(const platform::MouseButtonEvent& e);
        void on_mouse_move(const platform::MouseMoveEvent& e);
        void on_scroll(const platform::MouseScrollEvent& e);
        void on_focus_lost();

        void re_sync_from(const components::Transform& transform);
        void apply_look(components::Transform& transform);
        void apply_movement(f32 dt, components::Transform& transform) const;
        void apply_orbit(components::Transform& transform);
        void apply_pan(components::Transform& transform) const;
        void rebuild_rotation(components::Transform& transform) const;

        struct Goal {
            Vector3 position;
            Quaternion rotation;
        };

        Mode m_mode = Mode::Idle;
        std::optional<Goal> m_goal;
        platform::Window* m_window = nullptr;
        EditorInputManager* m_input = nullptr;
        Vector2 m_frame_delta{};
        f32 m_scroll = 0.0f;
        f32 m_yaw = 0.0f;
        f32 m_pitch = 0.0f;
        bool m_alt_held = false;
        bool m_sync_on_entry = false;

        EventListenerHandle m_key_handle;
        EventListenerHandle m_mouse_button_handle;
        EventListenerHandle m_mouse_move_handle;
        EventListenerHandle m_scroll_handle;
        EventListenerHandle m_focus_lost_handle;

        std::unordered_set<platform::KeyCode> m_held_keys;
    };
} // namespace star::editor
