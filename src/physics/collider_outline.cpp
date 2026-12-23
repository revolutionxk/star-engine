#include "star/physics/collider_outline.hpp"

#include "jolt_world.hpp"

namespace star::physics {
    resources::Mesh hull_of(const resources::Mesh& mesh) {
        const JoltInitGuard guard;
        const auto hull = hull_around(mesh);
        resources::Mesh shape;
        if (!hull)
            return shape;
        for (uint i = 0; i < hull->GetNumPoints(); ++i)
            shape.vertices.push_back({.position = from_jolt(hull->GetPoint(i) + hull->GetCenterOfMass())});
        std::vector<uint> corners(hull->GetNumPoints());
        for (uint face = 0; face < hull->GetNumFaces(); ++face) {
            const uint count = hull->GetFaceVertices(face, static_cast<uint>(corners.size()), corners.data());
            for (uint i = 2; i < count; ++i)
                shape.indices.insert(shape.indices.end(), {corners[0], corners[i - 1], corners[i]});
        }
        return shape;
    }
} // namespace star::physics
