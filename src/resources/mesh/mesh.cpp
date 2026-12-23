#include "star/resources/mesh/mesh.hpp"

#include <algorithm>
#include <utility>

namespace star::resources {
    std::vector<u32> Mesh::edges() const {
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
