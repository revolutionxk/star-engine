#include "star/resources/mesh/mesh_levels.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

#include <meshoptimizer.h>

namespace star::resources {
    constexpr std::size_t MOST_LEVELS = 6;
    constexpr std::size_t FEWEST_INDICES = 32 * 3;
    constexpr f32 LEAST_SAVED = 0.2f;
    constexpr f32 LARGEST_ERROR = 0.3f;
    constexpr f32 NORMAL_WEIGHT = 0.4f;
    constexpr f32 IMAGE_WEIGHT = 0.3f;

    u32 CoarseMesh::level_within(const f32 error) const {
        const auto too_coarse = std::ranges::upper_bound(levels, error, {}, &MeshLevel::error);
        return static_cast<u32>(too_coarse - levels.begin());
    }

    CoarseMesh make_coarse(const std::span<const graphics::Vertex> vertices, const std::span<const u32> indices) {
        CoarseMesh coarse;
        if (vertices.empty() || indices.size() <= FEWEST_INDICES)
            return coarse;

        constexpr std::array weights{NORMAL_WEIGHT, NORMAL_WEIGHT, NORMAL_WEIGHT, IMAGE_WEIGHT, IMAGE_WEIGHT};
        constexpr auto stride = sizeof(graphics::Vertex);
        const auto* places = &vertices.front().position.x;
        const auto* looks = &vertices.front().normal.x;
        const f32 size = meshopt_simplifyScale(places, vertices.size(), stride);

        std::vector from(indices.begin(), indices.end());
        f32 error = 0.0f;
        while (coarse.levels.size() < MOST_LEVELS && from.size() > FEWEST_INDICES) {
            std::vector<u32> to(from.size());
            f32 lost = 0.0f;
            to.resize(meshopt_simplifyWithAttributes(
                to.data(), from.data(), from.size(), places, vertices.size(), stride, looks, stride, weights.data(),
                weights.size(), nullptr, from.size() / 6 * 3, LARGEST_ERROR, meshopt_SimplifyLockBorder, &lost));
            if (to.empty() || static_cast<f32>(to.size()) > static_cast<f32>(from.size()) * (1.0f - LEAST_SAVED))
                break;
            meshopt_optimizeVertexCache(to.data(), to.data(), to.size(), vertices.size());
            error += lost * size;
            coarse.levels.push_back({.first = static_cast<u32>(indices.size() + coarse.indices.size()),
                                     .count = static_cast<u32>(to.size()),
                                     .error = error});
            coarse.indices.insert(coarse.indices.end(), to.begin(), to.end());
            from = std::move(to);
        }
        return coarse;
    }
} // namespace star::resources
