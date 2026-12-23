#pragma once

#include <functional>
#include <vector>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/entity.hpp"
#include "star/physics/physics_world.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::physics {
    struct PlacedMesh {
        Handle<resources::Mesh> mesh;
        Matrix4 place{Matrix4::identity()};
    };

    using MeshFinder = std::function<void(const ecs::Entity& collider, std::vector<PlacedMesh>& found)>;

    struct PlacedGround {
        ecs::Entity entity;
        ColliderDesc shape;
        u8 layer{DEFAULT_LAYER};
    };

    using GroundFinder = std::function<void(const ecs::World& world, std::vector<PlacedGround>& found)>;

    [[nodiscard]] ecs::Entity body_above(const ecs::Entity& collider);
    [[nodiscard]] ecs::Entity group_above(const ecs::Entity& collider);

    void describe_collider(const ecs::Entity& collider, const ecs::Entity& body, const MeshFinder& find_meshes,
                           std::vector<ColliderDesc>& parts);
} // namespace star::physics
