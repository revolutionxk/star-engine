#pragma once

#include <limits>

#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::ecs {
    struct RaycastHit {
        Entity entity;
        Vector3 point;
        Vector3 normal{Vector3::up()};
        f32 distance{0.0f};
    };

    struct RaycastOptions {
        f32 max_distance{std::numeric_limits<f32>::max()};
        Entity ignored;
    };
} // namespace star::ecs
