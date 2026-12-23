#include "collider_fit.hpp"

#include <algorithm>
#include <cmath>

#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/runtime/collision_meshes.hpp"

namespace star::editor {
    using physics::ColliderShape;

    static AABB bounds_inside(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        std::vector<physics::PlacedMesh> meshes;
        runtime::meshes_shown_by(entity, meshes);
        AABB all;
        for (const auto& [handle, place] : meshes)
            if (const auto* mesh = resources.get(handle))
                all.expand(mesh->bounds.transformed(place));
        return all;
    }

    components::Collider fitted_to_mesh(const ecs::Entity& entity, components::Collider collider,
                                        const resources::ResourceManager& resources) {
        const auto bounds = bounds_inside(entity, resources);
        if (!bounds.is_valid())
            return collider;
        const auto [position, rotation, scale] = ecs::world_matrix(entity).decompose();
        const Vector3 by{std::max(std::abs(scale.x), 1e-4f), std::max(std::abs(scale.y), 1e-4f),
                         std::max(std::abs(scale.z), 1e-4f)};
        const Vector3 size = bounds.half_extents() * by;
        const f32 across = std::max(size.x, size.z);
        collider.center = bounds.center();
        switch (collider.shape) {
            case ColliderShape::Box:
                collider.half_extents = bounds.half_extents();
                break;
            case ColliderShape::Sphere:
                collider.radius = std::max(across, size.y) / std::max({by.x, by.y, by.z});
                break;
            case ColliderShape::Capsule:
                collider.radius = across / std::max(by.x, by.z);
                collider.half_height = std::max(size.y - across, 0.01f) / by.y;
                break;
            case ColliderShape::Hull:
            case ColliderShape::Mesh:
                collider.center = {};
                break;
        }
        return collider;
    }

    components::Collider first_collider(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        components::Collider collider;
        if (const auto* renderer = entity.get<components::MeshRenderer>()) {
            if (renderer->mesh == resources.sphere_mesh())
                collider.shape = ColliderShape::Sphere;
            else if (renderer->mesh == resources.capsule_mesh())
                collider.shape = ColliderShape::Capsule;
        }
        return fitted_to_mesh(entity, collider, resources);
    }
} // namespace star::editor
