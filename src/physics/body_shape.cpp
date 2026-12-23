#include "star/physics/body_shape.hpp"

#include <algorithm>
#include <cmath>

#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"

namespace star::physics {
    static Vector3 scale_above(const ecs::Entity& entity) {
        Vector3 scale{1.0f, 1.0f, 1.0f};
        for (auto step = entity; step.is_valid(); step = step.parent())
            if (const auto* transform = step.get<components::Transform>())
                scale = scale * transform->scale;
        return scale;
    }

    static Matrix4 place_in(const ecs::Entity& entity, const ecs::Entity& body) {
        auto place = Matrix4::identity();
        for (auto step = entity; step.is_valid() && step != body; step = step.parent())
            if (const auto* transform = step.get<components::Transform>())
                place = transform->to_matrix() * place;
        return Matrix4::scale(scale_above(body)) * place;
    }

    ecs::Entity body_above(const ecs::Entity& collider) {
        for (auto step = collider; step.is_valid(); step = step.parent())
            if (step.has<components::RigidBody>() && step.has<components::Transform>())
                return step;
        return collider;
    }

    ecs::Entity group_above(const ecs::Entity& collider) {
        for (auto step = collider; step.is_valid(); step = step.parent())
            if (step.has<components::RigidBody>() || step.has<components::CharacterController>())
                return step;
        return collider;
    }

    void describe_collider(const ecs::Entity& entity, const ecs::Entity& body, const MeshFinder& find_meshes,
                           std::vector<ColliderDesc>& parts) {
        const auto& collider = *entity.get<components::Collider>();
        const auto place = place_in(entity, body);
        const auto add = [&](const Matrix4& at) -> ColliderDesc& {
            const auto [position, rotation, scale] = at.decompose();
            const Vector3 size{std::abs(scale.x), std::abs(scale.y), std::abs(scale.z)};
            parts.push_back({.shape = collider.shape,
                             .half_extents = collider.half_extents * size,
                             .radius = collider.radius * (collider.shape == ColliderShape::Sphere
                                                              ? std::max({size.x, size.y, size.z})
                                                              : std::max(size.x, size.z)),
                             .half_height = collider.half_height * size.y,
                             .mesh_scale = scale,
                             .position = position,
                             .rotation = rotation,
                             .friction = collider.friction,
                             .restitution = collider.restitution});
            return parts.back();
        };

        const auto centered = place * Matrix4::translate(collider.center);
        if (collider.shape != ColliderShape::Hull && collider.shape != ColliderShape::Mesh) {
            add(centered);
            return;
        }
        std::vector<PlacedMesh> meshes;
        if (collider.mesh.is_valid())
            meshes.push_back({collider.mesh});
        else if (find_meshes)
            find_meshes(entity, meshes);
        for (const auto& [mesh, at] : meshes)
            add(centered * at).mesh = mesh;
    }
} // namespace star::physics
