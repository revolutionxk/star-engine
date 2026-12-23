#include "collision_shapes.hpp"

#include <algorithm>
#include <cmath>

#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "welded_mesh.hpp"

// clang-format off
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
// clang-format on

using namespace JPH;

namespace star::physics {
    constexpr f32 SMALLEST_SIZE = 0.001f;
    constexpr f32 SMALLEST_SCALE = 0.0001f;
    constexpr f32 ROUNDED_EDGE = 0.05f;

    static f32 usable(const f32 size, const f32 smallest = SMALLEST_SIZE) {
        return std::isfinite(size) ? std::max(std::abs(size), smallest) : smallest;
    }

    static RefConst<Shape> box(const math::Vector3& half) {
        const Vec3 size{usable(half.x), usable(half.y), usable(half.z)};
        return new BoxShape(size, std::min(ROUNDED_EDGE, size.ReduceMin() * 0.5f));
    }

    RefConst<ConvexHullShape> hull_around(const resources::Mesh& mesh) {
        const auto points = welded(mesh).points;
        Array<Vec3> corners;
        corners.reserve(points.size());
        for (const auto& point : points)
            corners.push_back(to_jolt(point));
        ConvexHullShapeSettings settings{corners, ROUNDED_EDGE};
        const auto hull = settings.Create();
        return hull.IsValid() ? RefConst{static_cast<const ConvexHullShape*>(hull.Get().GetPtr())}
                              : RefConst<ConvexHullShape>{};
    }

    static RefConst<Shape> triangles_of(const resources::Mesh& mesh) {
        const auto [points, corners] = welded(mesh);
        VertexList vertices;
        for (const auto& point : points)
            vertices.emplace_back(point.x, point.y, point.z);
        IndexedTriangleList triangles;
        for (std::size_t i = 0; i + 2 < corners.size(); i += 3)
            triangles.emplace_back(corners[i], corners[i + 1], corners[i + 2], 0);
        const auto shape = MeshShapeSettings{std::move(vertices), std::move(triangles)}.Create();
        return shape.IsValid() ? RefConst<Shape>{shape.Get()} : RefConst<Shape>{};
    }

    RefConst<Shape> CollisionShapes::cooked(const Handle<resources::Mesh> handle, const bool is_hollow) {
        const auto* mesh = m_resources ? m_resources->get(handle) : nullptr;
        if (!mesh || mesh->vertices.empty())
            return {};
        auto& [hull, triangles] = m_cooked[handle];
        auto& shape = is_hollow ? triangles : hull;
        if (!shape)
            shape = is_hollow ? triangles_of(*mesh) : RefConst<Shape>{hull_around(*mesh).GetPtr()};
        if (!shape) {
            const auto bounds = mesh->bounding_box();
            shape =
                RotatedTranslatedShapeSettings{to_jolt(bounds.center()), Quat::sIdentity(), box(bounds.half_extents())}
                    .Create()
                    .Get();
        }
        return shape;
    }

    RefConst<Shape> CollisionShapes::single(const ColliderDesc& collider, const bool can_be_hollow) {
        switch (collider.shape) {
            case ColliderShape::Sphere:
                return new SphereShape(usable(collider.radius));
            case ColliderShape::Capsule:
                return new CapsuleShape(usable(collider.half_height), usable(collider.radius));
            case ColliderShape::Hull:
            case ColliderShape::Mesh: {
                const auto shape = cooked(collider.mesh, can_be_hollow && collider.shape == ColliderShape::Mesh);
                const auto size = [](const f32 scale) { return std::copysign(usable(scale, SMALLEST_SCALE), scale); };
                const Vec3 scale{size(collider.mesh_scale.x), size(collider.mesh_scale.y), size(collider.mesh_scale.z)};
                if (!shape || scale == Vec3::sReplicate(1.0f))
                    return shape;
                const auto scaled = shape->ScaleShape(scale);
                return scaled.IsValid() ? RefConst<Shape>{scaled.Get()} : shape;
            }
            case ColliderShape::Box:
                break;
        }
        return box(collider.half_extents);
    }

    RefConst<Shape> CollisionShapes::whole(const std::vector<ColliderDesc>& colliders, const bool can_be_hollow) {
        if (colliders.empty())
            return {};
        StaticCompoundShapeSettings all;
        for (const auto& collider : colliders) {
            const auto shape = single(collider, can_be_hollow);
            if (!shape)
                return {};
            const Vec3 position = to_jolt(collider.position);
            const Quat rotation = to_jolt(collider.rotation).Normalized();
            if (colliders.size() > 1)
                all.AddShape(position, rotation, shape);
            else if (position.IsNearZero() && rotation.IsClose(Quat::sIdentity()))
                return shape;
            else
                return new RotatedTranslatedShape(position, rotation, shape);
        }
        return all.Create().Get();
    }

    void CollisionShapes::forget_unused() {
        std::erase_if(m_cooked, [this](const auto& known) { return !m_resources || !m_resources->get(known.first); });
    }
} // namespace star::physics
