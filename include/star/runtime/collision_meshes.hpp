#pragma once

#include <vector>

#include "star/physics/body_shape.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::runtime {
    void grounds_in(const ecs::World& world, const resources::ResourceManager& resources,
                    std::vector<physics::PlacedGround>& found);
    void meshes_shown_by(const ecs::Entity& collider, std::vector<physics::PlacedMesh>& found);
} // namespace star::runtime
