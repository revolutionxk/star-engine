#pragma once

#include <string>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct MovedVertex {
        u32 vertex{0};
        Vector3 position;
        Vector3 normal;
    };

    struct Morph {
        std::string name;
        f32 weight{0.0f};
        std::vector<MovedVertex> moved;
    };
} // namespace star::resources
