#include "welded_mesh.hpp"

#include <algorithm>
#include <numeric>
#include <tuple>
#include <utility>

#include "star/resources/mesh/mesh.hpp"

namespace star::physics {
    WeldedMesh welded(const resources::Mesh& mesh) {
        const auto place = [&mesh](const u32 vertex) {
            const auto& position = mesh.vertices[vertex].position;
            return std::tuple{position.x, position.y, position.z};
        };
        std::vector<u32> order(mesh.vertices.size());
        std::iota(order.begin(), order.end(), 0u);
        std::ranges::sort(order, {}, place);

        WeldedMesh result;
        std::vector<u32> point_of(order.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            if (i == 0 || place(order[i]) != place(order[i - 1])) {
                const auto& position = mesh.vertices[order[i]].position;
                result.points.push_back({position.x, position.y, position.z});
            }
            point_of[order[i]] = static_cast<u32>(result.points.size() - 1);
        }
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const auto& first = mesh.vertices[mesh.indices[i]];
            const auto& second = mesh.vertices[mesh.indices[i + 1]];
            const auto& third = mesh.vertices[mesh.indices[i + 2]];
            const u32 a = point_of[mesh.indices[i]];
            u32 b = point_of[mesh.indices[i + 1]];
            u32 c = point_of[mesh.indices[i + 2]];
            const auto face = (second.position - first.position).cross(third.position - first.position);
            if (face.dot(first.normal + second.normal + third.normal) < 0.0f)
                std::swap(b, c);
            if (a != b && b != c && c != a)
                result.corners.insert(result.corners.end(), {a, b, c});
        }
        return result;
    }
} // namespace star::physics
