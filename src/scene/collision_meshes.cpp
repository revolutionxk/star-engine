#include "star/scene/collision_meshes.hpp"

#include "star/ecs/world.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/components/scatter.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/scene/scattering.hpp"
#include "star/scene/scene.hpp"

namespace star::scene {
    static void add_below(const ecs::Entity& entity, const Matrix4& place, std::vector<physics::PlacedMesh>& found) {
        for (const auto& child : entity.children()) {
            if (child.has<components::Collider>() || child.has<components::RigidBody>())
                continue;
            const auto* transform = child.get<components::Transform>();
            const auto at = transform ? place * transform->to_matrix() : place;
            if (const auto* renderer = child.get<components::MeshRenderer>(); renderer && renderer->mesh.is_valid())
                found.push_back({renderer->mesh, at});
            add_below(child, at, found);
        }
    }

    void grounds_in(const Scene& scene, const resources::ResourceManager& resources,
                    std::vector<physics::PlacedGround>& found) {
        const auto& world = scene.world();
        world.each<const components::Terrain>([&](const ecs::Entity& entity, const components::Terrain& terrain) {
            const auto* shape = resources.get(terrain.terrain);
            if (!shape || !terrain.collides)
                return;
            found.push_back(
                {.entity = entity,
                 .shapes = std::make_shared<const std::vector<physics::ColliderDesc>>(
                     1,
                     physics::ColliderDesc{.shape = physics::ColliderShape::Ground,
                                           .half_extents = Vector3{terrain.size, terrain.height, terrain.size} * 0.5f,
                                           .terrain = terrain.terrain,
                                           .terrain_revision = shape->revision,
                                           .friction = terrain.friction}),
                 .layer = terrain.layer});
        });
        world.each<const components::Scatter>([&](const ecs::Entity& entity, const components::Scatter& scatter) {
            const auto things =
                scatter.collides ? scene.scattering().things_of(entity, resources, scene.prefabs()) : nullptr;
            if (things && things->colliders && !things->colliders->empty())
                found.push_back(
                    {.entity = entity, .shapes = things->colliders, .layer = scatter.layer, .is_scattered = true});
        });
    }

    void meshes_shown_by(const ecs::Entity& collider, std::vector<physics::PlacedMesh>& found) {
        if (const auto* renderer = collider.get<components::MeshRenderer>(); renderer && renderer->mesh.is_valid())
            found.push_back({renderer->mesh});
        else
            add_below(collider, Matrix4::identity(), found);
    }
} // namespace star::scene
