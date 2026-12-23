#pragma once

#include <vector>

#include "star/physics/body_shape.hpp"

namespace star::runtime {
    void meshes_shown_by(const ecs::Entity& collider, std::vector<physics::PlacedMesh>& found);
} // namespace star::runtime
