#include "scene_camera.hpp"

#include <algorithm>
#include <cmath>

#include "placement.hpp"
#include "preferences.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"

namespace star::editor {
    constexpr f32 LOOK_SENSITIVITY = 0.003f;

    void SceneCamera::attach(EditorInputManager& input, platform::Window& window) {
        m_system.initialize(m_transform);
        m_system.attach(input, &window);
    }

    void SceneCamera::detach() {
        m_system.detach();
    }

    void SceneCamera::update(const f32 delta_time, const Preferences& preferences) {
        m_lens.fov_y = preferences.field_of_view;
        m_system.move_speed = preferences.fly_speed;
        m_system.speed_boost = preferences.fly_boost;
        m_system.look_sensitivity = LOOK_SENSITIVITY * preferences.look_speed;
        m_system.update(delta_time, m_transform);
    }

    Vector3 SceneCamera::point_ahead() const {
        return m_transform.position + m_transform.forward() * m_distance;
    }

    void SceneCamera::look_at(const std::vector<ecs::Entity>& entities, const resources::ResourceManager& resources) {
        AABB bounds;
        for (const auto& entity : entities)
            bounds.expand(bounds_of(entity, resources));
        if (!bounds.is_valid())
            return;
        const f32 radius = std::max(bounds.half_extents().length(), 0.5f);
        m_distance = radius / std::sin(radians(m_lens.fov_y) * 0.5f) * 1.15f;
        m_system.fly_to(bounds.center() - m_transform.forward() * m_distance, m_transform.rotation);
    }

    void SceneCamera::start_at_main_camera(const ecs::World& world) {
        world.each<const components::PrimaryCamera, const components::Transform>(
            [this](const ecs::Entity& entity, const auto&...) {
                m_transform = {.position = ecs::world_position(entity), .rotation = ecs::world_rotation(entity)};
            });
        m_system.initialize(m_transform);
    }

    void SceneCamera::look_from(const Vector3& side) {
        const auto pivot = point_ahead();
        m_system.fly_to(pivot + side * m_distance, Quaternion::looking_along(-side));
    }
} // namespace star::editor
