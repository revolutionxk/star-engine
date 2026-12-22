#include "star/scene/raycast.hpp"

#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::scene {
    static bool belongs_to(ecs::Entity entity, const ecs::Entity& tree) {
        while (tree.is_valid() && entity.is_valid() && entity != tree)
            entity = entity.parent();
        return tree.is_valid() && entity == tree;
    }

    std::optional<ecs::RaycastHit> raycast(const ecs::World& world, const resources::ResourceManager& resources,
                                           const Ray& ray, const ecs::RaycastOptions& options) {
        std::optional<ecs::RaycastHit> nearest;
        f32 reach = options.max_distance;
        world.each<const components::MeshRenderer>([&](const ecs::Entity& entity, const auto& renderer) {
            const auto* mesh = resources.get(renderer.mesh);
            if (!renderer.visible || !mesh || belongs_to(entity, options.ignored))
                return;
            const auto matrix = ecs::world_matrix(entity);
            const auto entry = ray.intersect(mesh->bounds.transformed(matrix));
            if (!entry || *entry > reach)
                return;

            const auto local = ray.transformed(matrix.inversed());
            for (std::size_t i = 0; i + 2 < mesh->indices.size(); i += 3) {
                const auto& a = mesh->vertices[mesh->indices[i]].position;
                const auto& b = mesh->vertices[mesh->indices[i + 1]].position;
                const auto& c = mesh->vertices[mesh->indices[i + 2]].position;
                const auto distance = local.intersect(a, b, c);
                if (!distance || *distance >= reach)
                    continue;
                reach = *distance;
                const auto normal =
                    matrix.transform_direction(b - a).cross(matrix.transform_direction(c - a)).normalized();
                nearest = ecs::RaycastHit{.entity = entity,
                                          .point = ray.at(reach),
                                          .normal = normal.dot(ray.direction) > 0.0f ? -normal : normal,
                                          .distance = reach};
            }
        });
        return nearest;
    }
} // namespace star::scene
