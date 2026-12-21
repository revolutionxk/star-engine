#pragma once

#include <flecs.h>

#include "star/ecs/components/transform.hpp"
#include "star/math/math.hpp"

namespace star::ecs {
    inline Matrix4 world_matrix(const flecs::entity entity) {
        const auto* transform = entity.try_get<components::Transform>();
        const Matrix4 local = transform ? transform->to_matrix() : Matrix4::identity();
        const flecs::entity parent = entity.parent();
        return parent.is_valid() ? world_matrix(parent) * local : local;
    }

    inline Vector3 world_position(const flecs::entity entity) {
        const Matrix4 world = world_matrix(entity);
        return {world[3].x, world[3].y, world[3].z};
    }

    inline Quaternion world_rotation(const flecs::entity entity) {
        const auto* transform = entity.try_get<components::Transform>();
        const Quaternion local = transform ? transform->rotation : Quaternion::identity();
        const flecs::entity parent = entity.parent();
        return parent.is_valid() ? world_rotation(parent) * local : local;
    }

    inline Vector3 world_to_local(const flecs::entity space, const Vector3& position) {
        const flecs::entity parent = space.parent();
        const Vector3 inherited = parent.is_valid() ? world_to_local(parent, position) : position;
        const auto* transform = space.try_get<components::Transform>();
        if (!transform)
            return inherited;
        return transform->rotation.inverse() * (inherited - transform->position) / transform->scale;
    }

    inline components::Transform local_transform(const flecs::entity entity, const Matrix4& world) {
        const flecs::entity parent = entity.parent();
        return components::Transform::from_matrix(parent.is_valid() ? world_matrix(parent).inversed() * world : world);
    }
} // namespace star::ecs
