#pragma once

#include <vector>

#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/entity.hpp"
#include "viewport_camera_system.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::editor {
    struct Preferences;

    class SceneCamera {
      public:
        void attach(EditorInputManager& input, platform::Window& window);
        void detach();

        void move_to(platform::Window& window) {
            m_system.move_to(window);
        }

        void update(f32 delta_time, const Preferences& preferences);

        void look_at(const std::vector<ecs::Entity>& entities, const resources::ResourceManager& resources);
        void look_from(const Vector3& side);
        void start_at_main_camera(const ecs::World& world);

        [[nodiscard]] Vector3 point_ahead() const;

        [[nodiscard]] const components::Camera& lens() const noexcept {
            return m_lens;
        }

        [[nodiscard]] const components::Transform& transform() const noexcept {
            return m_transform;
        }

      private:
        components::Transform m_transform{.position = {6.0f, 4.0f, 9.0f}};
        components::Camera m_lens;
        ViewportCameraSystem m_system;
        f32 m_distance{6.0f};
    };
} // namespace star::editor
