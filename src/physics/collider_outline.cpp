#include "star/physics/collider_outline.hpp"

#include "jolt_world.hpp"

namespace star::physics {
    std::vector<math::Vector3> edges_of_hull(const resources::Mesh& mesh) {
        const JoltInitGuard guard;
        const auto hull = hull_around(mesh);
        std::vector<math::Vector3> ends;
        if (!hull)
            return ends;
        const auto corner = [&hull](const uint index) {
            return from_jolt(hull->GetPoint(index) + hull->GetCenterOfMass());
        };
        std::vector<uint> corners(hull->GetNumPoints());
        for (uint face = 0; face < hull->GetNumFaces(); ++face) {
            const uint count = hull->GetFaceVertices(face, static_cast<uint>(corners.size()), corners.data());
            for (uint i = 0; i < count; ++i)
                if (const uint from = corners[i], to = corners[(i + 1) % count]; from < to) {
                    ends.push_back(corner(from));
                    ends.push_back(corner(to));
                }
        }
        return ends;
    }
} // namespace star::physics
