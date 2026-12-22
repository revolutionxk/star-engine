#include "placement.hpp"

#include <cmath>

#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::editor {
    constexpr f32 ALONG_THE_SURFACE = 0.5f;
    constexpr f32 FARTHEST_GROUND = 200.0f;
    constexpr f32 REACH_IN_THE_AIR = 10.0f;

    static void expand_by_meshes(AABB& bounds, const ecs::Entity& entity, const resources::ResourceManager& resources) {
        const auto* renderer = entity.get<components::MeshRenderer>();
        const auto* mesh = renderer ? resources.get(renderer->mesh) : nullptr;
        if (mesh && mesh->bounds.is_valid())
            bounds.expand(mesh->bounds.transformed(ecs::world_matrix(entity)));
        for (const auto& child : entity.children())
            expand_by_meshes(bounds, child, resources);
    }

    static void expand_by_places(AABB& bounds, const ecs::Entity& entity) {
        bounds.expand(ecs::world_position(entity));
        for (const auto& child : entity.children())
            expand_by_places(bounds, child);
    }

    AABB bounds_of(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        AABB bounds;
        expand_by_meshes(bounds, entity, resources);
        if (!bounds.is_valid())
            expand_by_places(bounds, entity);
        return bounds;
    }

    ecs::RaycastHit ground_under(const Ray& ray) {
        const f32 distance = ray.intersect_plane({}, Vector3::up()).value_or(FARTHEST_GROUND);
        return {.point = ray.at(distance < FARTHEST_GROUND ? distance : REACH_IN_THE_AIR)};
    }

    Vector3 resting_place(const ecs::RaycastHit& surface, const AABB& bounds, const f32 step) {
        const auto& normal = surface.normal;
        f32 depth = 0.0f;
        for (int axis = 0; axis < 3; ++axis)
            depth += normal[axis] * (normal[axis] > 0.0f ? bounds.min[axis] : bounds.max[axis]);

        auto place = surface.point + normal * -depth;
        for (int axis = 0; axis < 3 && step > 0.0f; ++axis)
            if (std::abs(normal[axis]) < ALONG_THE_SURFACE)
                place[axis] = std::round(place[axis] / step) * step;
        return place;
    }
} // namespace star::editor
