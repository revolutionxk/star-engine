#include "scene_camera.hpp"

#include <algorithm>
#include <cmath>

#include "preferences.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"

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

    static AABB bounds_of(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        AABB bounds = AABB::from_point(ecs::world_position(entity));
        const auto* renderer = entity.get<components::MeshRenderer>();
        const auto* mesh = renderer ? resources.get(renderer->mesh) : nullptr;
        if (mesh && mesh->bounds.is_valid())
            bounds.expand(mesh->bounds.transformed(ecs::world_matrix(entity)));
        for (const auto& child : entity.children())
            bounds.expand(bounds_of(child, resources));
        return bounds;
    }

    void SceneCamera::look_at(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        const auto bounds = bounds_of(entity, resources);
        const f32 radius = std::max(bounds.half_extents().length(), 0.5f);
        m_distance = radius / std::sin(radians(m_lens.fov_y) * 0.5f) * 1.15f;
        m_system.fly_to(bounds.center() - m_transform.forward() * m_distance, m_transform.rotation);
    }

    void SceneCamera::look_from(const Vector3& side) {
        const auto pivot = point_ahead();
        m_system.fly_to(pivot + side * m_distance, Quaternion::looking_along(-side));
    }
} // namespace star::editor
