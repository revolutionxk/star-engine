#include "star/resources/mesh/mesh_bvh.hpp"

#include <algorithm>

#include "star/resources/mesh/mesh.hpp"

namespace star::resources {
    constexpr std::size_t TRIANGLES_PER_PART = 48;
    constexpr std::size_t MOST_PARTS = 192;

    std::vector<MeshBvh::Triangle> MeshBvh::triangles_of(const Mesh& mesh) {
        std::vector<Triangle> triangles;
        triangles.reserve(mesh.indices.size() / 3);
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const auto& a = mesh.vertices[mesh.indices[i]];
            const auto& b = mesh.vertices[mesh.indices[i + 1]];
            const auto& c = mesh.vertices[mesh.indices[i + 2]];
            const Vector3 ab = b.position - a.position;
            const Vector3 ac = c.position - a.position;
            const Vector3 across = ab.cross(ac);
            if (across.length_squared() < 1e-20f)
                continue;
            const bool is_flipped = across.dot(a.normal + b.normal + c.normal) < 0.0f;
            triangles.push_back({a.position, ab, ac, (is_flipped ? -across : across).normalized()});
        }
        return triangles;
    }

    MeshBvh::MeshBvh(std::vector<Triangle> triangles) {
        std::vector<AABB> boxes;
        boxes.reserve(triangles.size());
        for (const auto& [corner, ab, ac, normal] : triangles) {
            auto box = AABB::from_point(corner);
            box.expand(corner + ab);
            box.expand(corner + ac);
            boxes.push_back(box);
        }
        m_tree = math::Bvh{boxes};
        m_parts = m_tree.parts(std::clamp<std::size_t>(triangles.size() / TRIANGLES_PER_PART, 1, MOST_PARTS));
        m_triangles.reserve(triangles.size());
        for (const u32 index : m_tree.order())
            m_triangles.push_back(triangles[index]);
    }

    bool MeshBvh::meets(const Triangle& triangle, const Vector3& origin, const Vector3& direction, f32& reach) {
        const Vector3 across = direction.cross(triangle.ac);
        const f32 facing = triangle.ab.dot(across);
        if (facing == 0.0f)
            return false;
        const f32 inverse = 1.0f / facing;
        const Vector3 from_corner = origin - triangle.corner;
        const f32 u = from_corner.dot(across) * inverse;
        if (u < 0.0f || u > 1.0f)
            return false;
        const Vector3 up = from_corner.cross(triangle.ab);
        const f32 v = direction.dot(up) * inverse;
        if (v < 0.0f || u + v > 1.0f)
            return false;
        const f32 distance = triangle.ac.dot(up) * inverse;
        if (distance <= 0.0f || distance >= reach)
            return false;
        reach = distance;
        return true;
    }

    bool MeshBvh::closest(const Vector3& origin, const Vector3& direction, f32& reach, MeshHit& hit,
                          const u32 part) const {
        bool has_hit = false;
        m_tree.walk(
            origin, direction, reach,
            [&](const u32 slot, f32& limit) {
                if (meets(m_triangles[slot], origin, direction, limit)) {
                    hit = {limit, m_triangles[slot].normal};
                    has_hit = true;
                }
                return false;
            },
            part);
        return has_hit;
    }

    bool MeshBvh::blocks(const Vector3& origin, const Vector3& direction, f32 reach, const u32 part) const {
        bool has_hit = false;
        m_tree.walk(
            origin, direction, reach,
            [&](const u32 slot, f32& limit) {
                has_hit = meets(m_triangles[slot], origin, direction, limit);
                return has_hit;
            },
            part);
        return has_hit;
    }
} // namespace star::resources
