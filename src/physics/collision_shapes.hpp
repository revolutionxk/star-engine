#pragma once

#include <type_traits>
#include <unordered_map>
#include <vector>

#include "star/physics/physics_world.hpp"

// clang-format off
#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
// clang-format on

namespace star::physics {
    [[nodiscard]] inline JPH::Vec3 to_jolt(const Vector3& v) {
        return {v.x, v.y, v.z};
    }

    [[nodiscard]] inline JPH::Quat to_jolt(const Quaternion& q) {
        return {q.x, q.y, q.z, q.w};
    }

    [[nodiscard]] inline Vector3 from_jolt(const JPH::Vec3& v) {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    [[nodiscard]] JPH::RefConst<JPH::ConvexHullShape> hull_around(const resources::Mesh& mesh);

    class CollisionShapes {
      public:
        void take_meshes_from(const resources::ResourceManager& resources) noexcept {
            m_resources = &resources;
        }

        void forget_unused();
        [[nodiscard]] JPH::RefConst<JPH::Shape> whole(const std::vector<ColliderDesc>& colliders, bool can_be_hollow);

      private:
        struct Cooked {
            JPH::RefConst<JPH::Shape> hull;
            JPH::RefConst<JPH::Shape> triangles;
        };

        [[nodiscard]] JPH::RefConst<JPH::Shape> single(const ColliderDesc& collider, bool can_be_hollow);
        [[nodiscard]] JPH::RefConst<JPH::Shape> ground(const ColliderDesc& collider) const;
        [[nodiscard]] JPH::RefConst<JPH::Shape> cooked(Handle<resources::Mesh> handle, bool is_hollow);

        const resources::ResourceManager* m_resources{nullptr};
        std::unordered_map<Handle<resources::Mesh>, Cooked> m_cooked;
    };
} // namespace star::physics
