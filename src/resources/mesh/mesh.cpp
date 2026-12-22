#include "star/resources/mesh/mesh.hpp"

namespace star::resources {
    AABB Mesh::bounding_box() const {
        if (vertices.empty())
            return {};
        auto box = AABB::from_point(vertices.front().position);
        for (const auto& vertex : vertices)
            box.expand(vertex.position);
        return box;
    }

    Mesh Mesh::cube(const f32 size) {
        Mesh mesh;

        mesh.vertices = {
            {{-size, -size, size}, {0, 0, 1}, {0, 0}, {1, 0, 0}, {0, 1, 0}},
            {{size, -size, size}, {0, 0, 1}, {1, 0}, {1, 0, 0}, {0, 1, 0}},
            {{size, size, size}, {0, 0, 1}, {1, 1}, {1, 0, 0}, {0, 1, 0}},
            {{-size, size, size}, {0, 0, 1}, {0, 1}, {1, 0, 0}, {0, 1, 0}},
            {{-size, -size, -size}, {0, 0, -1}, {1, 0}, {-1, 0, 0}, {0, 1, 0}},
            {{-size, size, -size}, {0, 0, -1}, {1, 1}, {-1, 0, 0}, {0, 1, 0}},
            {{size, size, -size}, {0, 0, -1}, {0, 1}, {-1, 0, 0}, {0, 1, 0}},
            {{size, -size, -size}, {0, 0, -1}, {0, 0}, {-1, 0, 0}, {0, 1, 0}},
            {{-size, -size, -size}, {-1, 0, 0}, {0, 0}, {0, 0, -1}, {0, 1, 0}},
            {{-size, -size, size}, {-1, 0, 0}, {1, 0}, {0, 0, -1}, {0, 1, 0}},
            {{-size, size, size}, {-1, 0, 0}, {1, 1}, {0, 0, -1}, {0, 1, 0}},
            {{-size, size, -size}, {-1, 0, 0}, {0, 1}, {0, 0, -1}, {0, 1, 0}},
            {{size, -size, -size}, {1, 0, 0}, {1, 0}, {0, 0, 1}, {0, 1, 0}},
            {{size, size, -size}, {1, 0, 0}, {1, 1}, {0, 0, 1}, {0, 1, 0}},
            {{size, size, size}, {1, 0, 0}, {0, 1}, {0, 0, 1}, {0, 1, 0}},
            {{size, -size, size}, {1, 0, 0}, {0, 0}, {0, 0, 1}, {0, 1, 0}},
            {{-size, size, -size}, {0, 1, 0}, {0, 1}, {1, 0, 0}, {0, 0, -1}},
            {{-size, size, size}, {0, 1, 0}, {0, 0}, {1, 0, 0}, {0, 0, -1}},
            {{size, size, size}, {0, 1, 0}, {1, 0}, {1, 0, 0}, {0, 0, -1}},
            {{size, size, -size}, {0, 1, 0}, {1, 1}, {1, 0, 0}, {0, 0, -1}},
            {{-size, -size, -size}, {0, -1, 0}, {1, 1}, {1, 0, 0}, {0, 0, 1}},
            {{size, -size, -size}, {0, -1, 0}, {0, 1}, {1, 0, 0}, {0, 0, 1}},
            {{size, -size, size}, {0, -1, 0}, {0, 0}, {1, 0, 0}, {0, 0, 1}},
            {{-size, -size, size}, {0, -1, 0}, {1, 0}, {1, 0, 0}, {0, 0, 1}},
        };

        mesh.indices = {0,  2,  1,  2,  0,  3,  4,  6,  5,  6,  4,  7,  8,  10, 9,  10, 8,  11,
                        12, 14, 13, 14, 12, 15, 16, 18, 17, 18, 16, 19, 20, 22, 21, 22, 20, 23};

        return mesh;
    }

    Mesh Mesh::sphere(const f32 radius, const u32 segments, const u32 rings) {
        Mesh mesh;

        for (u32 y = 0; y <= rings; ++y) {
            for (u32 x = 0; x <= segments; ++x) {
                const f32 x_segment = static_cast<f32>(x) / static_cast<f32>(segments);
                const f32 y_segment = static_cast<f32>(y) / static_cast<f32>(rings);
                const f32 x_pos = radius * std::cos(x_segment * 2.0f * math::Constantsf::pi) *
                                  std::sin(y_segment * math::Constantsf::pi);
                const f32 y_pos = radius * std::cos(y_segment * math::Constantsf::pi);
                const f32 z_pos = radius * std::sin(x_segment * 2.0f * math::Constantsf::pi) *
                                  std::sin(y_segment * math::Constantsf::pi);

                Vector3 position = {x_pos, y_pos, z_pos};
                Vector3 normal = position.normalized();
                const Vector2 tex_coord = {x_segment, y_segment};
                Vector3 tangent = {-std::sin(x_segment * 2.0f * math::Constantsf::pi), 0.0f,
                                   std::cos(x_segment * 2.0f * math::Constantsf::pi)};
                const Vector3 bitangent = normal.cross(tangent);

                mesh.vertices.push_back({position, normal, tex_coord, tangent, bitangent});
            }
        }

        for (u32 y = 0; y < rings; ++y) {
            for (u32 x = 0; x < segments; ++x) {
                u32 first = (y * (segments + 1)) + x;
                u32 second = first + segments + 1;

                mesh.indices.push_back(first);
                mesh.indices.push_back(second);
                mesh.indices.push_back(first + 1);

                mesh.indices.push_back(second);
                mesh.indices.push_back(second + 1);
                mesh.indices.push_back(first + 1);
            }
        }

        return mesh;
    }

    Mesh Mesh::plane() {
        Mesh mesh;
        mesh.vertices = {
            {{-0.5f, 0.0f, -0.5f}, {0, 1, 0}, {0, 0}, {1, 0, 0}, {0, 0, 1}},
            {{0.5f, 0.0f, -0.5f}, {0, 1, 0}, {1, 0}, {1, 0, 0}, {0, 0, 1}},
            {{0.5f, 0.0f, 0.5f}, {0, 1, 0}, {1, 1}, {1, 0, 0}, {0, 0, 1}},
            {{-0.5f, 0.0f, 0.5f}, {0, 1, 0}, {0, 1}, {1, 0, 0}, {0, 0, 1}},
        };

        mesh.indices = {0, 1, 2, 2, 3, 0};

        return mesh;
    }
} // namespace star::resources
