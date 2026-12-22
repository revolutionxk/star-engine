#pragma once

#include "star/math/math.hpp"

namespace star::graphics {
    struct Vertex {
        Vector3 position;
        Vector3 normal;
        Vector2 tex_coords;
        Vector4 tangent;
    };
} // namespace star::graphics
