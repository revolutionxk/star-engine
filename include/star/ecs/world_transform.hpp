#pragma once

#include "star/ecs/components/transform.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::ecs {
    inline Matrix4 world_matrix(const Entity& entity) {
        const auto* transform = entity.get<components::Transform>();
        const Matrix4 local = transform ? transform->to_matrix() : Matrix4::identity();
        const Entity parent = entity.parent();
        return parent.is_valid() ? world_matrix(parent) * local : local;
    }

    inline Vector3 world_position(const Entity& entity) {
        const Matrix4 world = world_matrix(entity);
        return {world[3].x, world[3].y, world[3].z};
    }

    inline Quaternion world_rotation(const Entity& entity) {
        const auto* transform = entity.get<components::Transform>();
        const Quaternion local = transform ? transform->rotation : Quaternion::identity();
        const Entity parent = entity.parent();
        return parent.is_valid() ? world_rotation(parent) * local : local;
    }

    inline Vector3 world_forward(const Entity& entity) {
        return world_rotation(entity) * Vector3::forward();
    }

    inline Vector3 world_to_local(const Entity& space, const Vector3& position) {
        const Entity parent = space.parent();
        const Vector3 inherited = parent.is_valid() ? world_to_local(parent, position) : position;
        const auto* transform = space.get<components::Transform>();
        if (!transform)
            return inherited;
        return transform->rotation.inverse() * (inherited - transform->position) / transform->scale;
    }

    inline components::Transform local_transform(const Entity& entity, const Matrix4& world) {
        const Entity parent = entity.parent();
        return components::Transform::from_matrix(parent.is_valid() ? world_matrix(parent).inversed() * world : world);
    }
} // namespace star::ecs
