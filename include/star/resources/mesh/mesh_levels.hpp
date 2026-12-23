#pragma once

#include <span>
#include <vector>

#include "star/core/types.hpp"
#include "star/graphics/vertex.hpp"

namespace star::resources {
    struct MeshLevel {
        u32 first{0};
        u32 count{0};
        f32 error{0.0f};
    };

    struct CoarseMesh {
        std::vector<u32> indices;
        std::vector<MeshLevel> levels;

        [[nodiscard]] const MeshLevel* level(const u32 number) const {
            return number > 0 && number <= levels.size() ? &levels[number - 1] : nullptr;
        }

        [[nodiscard]] u32 level_within(f32 error) const;
    };

    [[nodiscard]] CoarseMesh make_coarse(std::span<const graphics::Vertex> vertices, std::span<const u32> indices);
} // namespace star::resources
