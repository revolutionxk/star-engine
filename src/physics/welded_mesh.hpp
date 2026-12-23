#pragma once

#include <vector>

#include "star/math/math.hpp"

namespace star::resources {
    struct Mesh;
} // namespace star::resources

namespace star::physics {
    struct WeldedMesh {
        std::vector<Vector3> points;
        std::vector<u32> corners;
    };

    [[nodiscard]] WeldedMesh welded(const resources::Mesh& mesh);
} // namespace star::physics
