#pragma once

#include <vector>

#include "star/physics/body_shape.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;

    void grounds_in(const Scene& scene, const resources::ResourceManager& resources,
                    std::vector<physics::PlacedGround>& found);
    void meshes_shown_by(const ecs::Entity& collider, std::vector<physics::PlacedMesh>& found);
} // namespace star::scene
