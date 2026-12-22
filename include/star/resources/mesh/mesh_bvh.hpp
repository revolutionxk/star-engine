#pragma once

#include <vector>

#include "star/math/bvh.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Mesh;

    struct MeshHit {
        f32 distance{0.0f};
        Vector3 normal;
    };

    class MeshBvh {
      public:
        struct Triangle {
            Vector3 corner;
            Vector3 ab;
            Vector3 ac;
            Vector3 normal;
        };

        explicit MeshBvh(std::vector<Triangle> triangles);

        [[nodiscard]] static std::vector<Triangle> triangles_of(const Mesh& mesh);

        [[nodiscard]] const std::vector<math::Bvh::Part>& parts() const noexcept {
            return m_parts;
        }

        [[nodiscard]] bool closest(const Vector3& origin, const Vector3& direction, f32& reach, MeshHit& hit,
                                   u32 part = 0) const;
        [[nodiscard]] bool blocks(const Vector3& origin, const Vector3& direction, f32 reach, u32 part = 0) const;

      private:
        [[nodiscard]] static bool meets(const Triangle& triangle, const Vector3& origin, const Vector3& direction,
                                        f32& reach);

        math::Bvh m_tree;
        std::vector<math::Bvh::Part> m_parts;
        std::vector<Triangle> m_triangles;
    };
} // namespace star::resources
