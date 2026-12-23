#pragma once

#include <array>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    struct Vertex {
        Vector3 position;
        Vector3 normal;
        Vector2 tex_coords;
        Vector4 tangent;
    };

    struct SkinVertex {
        std::array<i16, 4> joints{};
        std::array<u8, 4> weights{};
    };
} // namespace star::graphics
