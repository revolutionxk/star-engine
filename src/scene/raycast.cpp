#include "star/scene/raycast.hpp"

#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/scene/skinning.hpp"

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
        Skinning skinning;
        world.each<const components::MeshRenderer>([&](const ecs::Entity& entity, const auto& renderer) {
            const auto* mesh = resources.get(renderer.mesh);
            if (!renderer.visible || !mesh || belongs_to(entity, options.ignored))
                return;
            const auto skinned = skinning.skin(entity, renderer.mesh, resources);
            const auto matrix = ecs::world_matrix(skinned ? skinned->body : entity);
            const auto entry = ray.intersect((skinned ? skinned->bounds : mesh->bounds).transformed(matrix));
            if (!entry || *entry > reach)
                return;

            const auto positions = skinned ? skinned->positions(*mesh) : std::vector<Vector3>{};
            const auto position = [&](const u32 vertex) {
                return skinned ? positions[vertex] : mesh->vertices[vertex].position;
            };
            const auto local = ray.transformed(matrix.inversed());
            for (std::size_t i = 0; i + 2 < mesh->indices.size(); i += 3) {
                const auto a = position(mesh->indices[i]);
                const auto b = position(mesh->indices[i + 1]);
                const auto c = position(mesh->indices[i + 2]);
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
        world.each<const components::Terrain>([&](const ecs::Entity& entity, const components::Terrain& terrain) {
            const auto* shape = resources.get(terrain.terrain);
            if (!shape || belongs_to(entity, options.ignored))
                return;
            const resources::TerrainPlace ground{*shape, ecs::world_position(entity), terrain.size, terrain.height};
            if (const auto point = ground.hit_by(ray, reach)) {
                reach = point->distance_to(ray.origin);
                nearest = ecs::RaycastHit{
                    .entity = entity, .point = *point, .normal = ground.normal_under(*point), .distance = reach};
            }
        });
        return nearest;
    }
} // namespace star::scene
