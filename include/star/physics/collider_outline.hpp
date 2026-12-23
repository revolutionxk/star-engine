#pragma once

#include <vector>

#include "star/math/math.hpp"

namespace star::resources {
    struct Mesh;
} // namespace star::resources

namespace star::physics {
    [[nodiscard]] std::vector<Vector3> edges_of_hull(const resources::Mesh& mesh);
} // namespace star::physics
