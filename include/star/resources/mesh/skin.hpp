#pragma once

#include <string>
#include <vector>

#include "star/graphics/vertex.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Skin {
        std::vector<std::string> joints;
        std::vector<Matrix4> inverse_binds;
        std::vector<AABB> bounds;
        std::vector<graphics::SkinVertex> vertices;

        [[nodiscard]] bool is_empty() const noexcept {
            return vertices.empty();
        }
    };
} // namespace star::resources
