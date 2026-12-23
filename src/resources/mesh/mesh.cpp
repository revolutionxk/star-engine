#include "star/resources/mesh/mesh.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <tuple>
#include <utility>

namespace star::resources {
    constexpr f32 SMOOTH_TURN = 0.906f;

    MeshLevel Mesh::level(const u32 number) const {
        const auto* coarser = coarse.level(number);
        return coarser ? *coarser : MeshLevel{.count = static_cast<u32>(indices.size())};
    }

    std::span<const u32> Mesh::indices_of(const MeshLevel& level) const {
        const auto full = static_cast<u32>(indices.size());
        return level.first < full ? std::span{indices}.subspan(level.first, level.count)
                                  : std::span{coarse.indices}.subspan(level.first - full, level.count);
    }

    std::vector<u32> Mesh::edges(const std::span<const u32> indices) {
        std::vector<std::pair<u32, u32>> pairs;
        pairs.reserve(indices.size());
        for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
            for (const auto& [from, to] : {std::pair{indices[i], indices[i + 1]},
                                           {indices[i + 1], indices[i + 2]},
                                           {indices[i + 2], indices[i]}})
                pairs.push_back(std::minmax(from, to));
        std::ranges::sort(pairs);
        const auto repeated = std::ranges::unique(pairs);
        pairs.erase(repeated.begin(), repeated.end());

        std::vector<u32> ends;
        ends.reserve(pairs.size() * 2);
        for (const auto& [from, to] : pairs)
            ends.insert(ends.end(), {from, to});
        return ends;
    }

    static std::vector<u32> joined_corners(const std::vector<graphics::Vertex>& vertices) {
        const auto place = [&vertices](const u32 index) {
            const auto& position = vertices[index].position;
            return std::tuple{position.x, position.y, position.z};
        };
        std::vector<u32> order(vertices.size());
        std::iota(order.begin(), order.end(), 0u);
        std::ranges::sort(order, {}, place);
        std::vector<u32> joined(vertices.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            joined[order[i]] = i > 0 && place(order[i]) == place(order[i - 1]) ? joined[order[i - 1]] : order[i];
        return joined;
    }

    std::vector<u32> Mesh::outline() const {
        struct Side {
            std::pair<u32, u32> ends;
            Vector3 normal;
        };

        const auto joined = joined_corners(vertices);
        std::vector<Side> sides;
        sides.reserve(indices.size());
        for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
            const std::array corners{joined[indices[i]], joined[indices[i + 1]], joined[indices[i + 2]]};
            const auto& origin = vertices[corners[0]].position;
            const auto normal =
                (vertices[corners[1]].position - origin).cross(vertices[corners[2]].position - origin).normalized();
            for (std::size_t side = 0; side < corners.size(); ++side)
                sides.push_back({std::minmax({corners[side], corners[(side + 1) % corners.size()]}), normal});
        }
        std::ranges::sort(sides, {}, &Side::ends);

        std::vector<u32> ends;
        for (auto first = sides.begin(); first != sides.end();) {
            const auto last =
                std::find_if(first, sides.end(), [&](const Side& side) { return side.ends != first->ends; });
            const bool is_smooth = last - first == 2 && first->normal.dot((first + 1)->normal) > SMOOTH_TURN;
            if (!is_smooth)
                ends.insert(ends.end(), {first->ends.first, first->ends.second});
            first = last;
        }
        return ends;
    }

    AABB Mesh::bounding_box() const {
        if (vertices.empty())
            return {};
        auto box = AABB::from_point(vertices.front().position);
        for (const auto& vertex : vertices)
            box.expand(vertex.position);
        for (const auto& morph : morphs)
            for (const auto& moved : morph.moved)
                box.expand(vertices[moved.vertex].position + moved.position);
        return box;
    }

    Mesh Mesh::cube(const f32 size) {
        Mesh mesh;

        mesh.vertices = {
            {{-size, -size, size}, {0, 0, 1}, {0, 0}, {1, 0, 0, -1}},
            {{size, -size, size}, {0, 0, 1}, {1, 0}, {1, 0, 0, -1}},
            {{size, size, size}, {0, 0, 1}, {1, 1}, {1, 0, 0, -1}},
            {{-size, size, size}, {0, 0, 1}, {0, 1}, {1, 0, 0, -1}},
            {{-size, -size, -size}, {0, 0, -1}, {1, 0}, {-1, 0, 0, -1}},
            {{-size, size, -size}, {0, 0, -1}, {1, 1}, {-1, 0, 0, -1}},
            {{size, size, -size}, {0, 0, -1}, {0, 1}, {-1, 0, 0, -1}},
            {{size, -size, -size}, {0, 0, -1}, {0, 0}, {-1, 0, 0, -1}},
            {{-size, -size, -size}, {-1, 0, 0}, {0, 0}, {0, 0, 1, -1}},
            {{-size, -size, size}, {-1, 0, 0}, {1, 0}, {0, 0, 1, -1}},
            {{-size, size, size}, {-1, 0, 0}, {1, 1}, {0, 0, 1, -1}},
            {{-size, size, -size}, {-1, 0, 0}, {0, 1}, {0, 0, 1, -1}},
            {{size, -size, -size}, {1, 0, 0}, {1, 0}, {0, 0, -1, -1}},
            {{size, size, -size}, {1, 0, 0}, {1, 1}, {0, 0, -1, -1}},
            {{size, size, size}, {1, 0, 0}, {0, 1}, {0, 0, -1, -1}},
            {{size, -size, size}, {1, 0, 0}, {0, 0}, {0, 0, -1, -1}},
            {{-size, size, -size}, {0, 1, 0}, {0, 1}, {1, 0, 0, -1}},
            {{-size, size, size}, {0, 1, 0}, {0, 0}, {1, 0, 0, -1}},
            {{size, size, size}, {0, 1, 0}, {1, 0}, {1, 0, 0, -1}},
            {{size, size, -size}, {0, 1, 0}, {1, 1}, {1, 0, 0, -1}},
            {{-size, -size, -size}, {0, -1, 0}, {1, 1}, {-1, 0, 0, -1}},
            {{size, -size, -size}, {0, -1, 0}, {0, 1}, {-1, 0, 0, -1}},
            {{size, -size, size}, {0, -1, 0}, {0, 0}, {-1, 0, 0, -1}},
            {{-size, -size, size}, {0, -1, 0}, {1, 0}, {-1, 0, 0, -1}},
        };

        mesh.indices = {0,  2,  1,  2,  0,  3,  4,  6,  5,  6,  4,  7,  8,  10, 9,  10, 8,  11,
                        12, 14, 13, 14, 12, 15, 16, 18, 17, 18, 16, 19, 20, 22, 21, 22, 20, 23};

        return mesh;
    }

    static Mesh rounded(const f32 radius, const f32 half_height, const u32 segments, const u32 rings) {
        const bool has_side = half_height > 0.0f;
        const u32 rows = has_side ? rings + 1 : rings;
        const f32 length = math::Constantsf::pi * radius + 2.0f * half_height;
        Mesh mesh;
        for (u32 y = 0; y <= rows; ++y) {
            const bool is_below = has_side && y > rings / 2;
            const f32 angle = static_cast<f32>(is_below ? y - 1 : y) / static_cast<f32>(rings) * math::Constantsf::pi;
            const f32 v = (angle * radius + (is_below ? 2.0f * half_height : 0.0f)) / length;
            const f32 lift = is_below ? -half_height : half_height;
            for (u32 x = 0; x <= segments; ++x) {
                const f32 u = static_cast<f32>(x) / static_cast<f32>(segments);
                const f32 around = u * 2.0f * math::Constantsf::pi;
                const Vector3 normal{std::cos(around) * std::sin(angle), std::cos(angle),
                                     std::sin(around) * std::sin(angle)};
                const Vector4 tangent{-std::sin(around), 0.0f, std::cos(around), -1.0f};
                mesh.vertices.push_back({normal * radius + Vector3{0.0f, lift, 0.0f}, normal, {u, v}, tangent});
            }
        }

        for (u32 y = 0; y < rows; ++y) {
            for (u32 x = 0; x < segments; ++x) {
                const u32 first = y * (segments + 1) + x;
                const u32 second = first + segments + 1;
                mesh.indices.insert(mesh.indices.end(), {first, second, first + 1, second, second + 1, first + 1});
            }
        }
        return mesh;
    }

    Mesh Mesh::sphere(const f32 radius, const u32 segments, const u32 rings) {
        return rounded(radius, 0.0f, segments, rings);
    }

    Mesh Mesh::capsule(const f32 radius, const f32 half_height, const u32 segments, const u32 rings) {
        return rounded(radius, half_height, segments, rings);
    }

    Mesh Mesh::plane() {
        Mesh mesh;
        mesh.vertices = {
            {{-0.5f, 0.0f, -0.5f}, {0, 1, 0}, {0, 0}, {1, 0, 0, 1}},
            {{0.5f, 0.0f, -0.5f}, {0, 1, 0}, {1, 0}, {1, 0, 0, 1}},
            {{0.5f, 0.0f, 0.5f}, {0, 1, 0}, {1, 1}, {1, 0, 0, 1}},
            {{-0.5f, 0.0f, 0.5f}, {0, 1, 0}, {0, 1}, {1, 0, 0, 1}},
        };

        mesh.indices = {0, 1, 2, 2, 3, 0};

        return mesh;
    }
} // namespace star::resources
