#include "light_aim.hpp"

#include "star/ecs/world_transform.hpp"

namespace star::editor {
    void aim(const ecs::Entity& entity, const Vector3& world_direction) {
        const auto parent = entity.parent();
        const auto direction =
            parent.is_valid() ? ecs::world_rotation(parent).inverse() * world_direction : world_direction;
        entity.get_mut<components::Transform>()->rotation = Quaternion::looking_along(direction);
    }

    std::optional<Vector2> place_in_view(const Matrix4& view_projection, const Vector3& direction) {
        const auto clip = view_projection * Vector4{direction.x, direction.y, direction.z, 0.0f};
        if (clip.w <= 1e-4f)
            return std::nullopt;
        return Vector2{clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f};
    }

    Vector3 sky_direction_at(const Matrix4& view_projection, const Vector2& place) {
        const auto unproject = [inverse = view_projection.inversed(), &place](const f32 depth) {
            const auto point = inverse * Vector4{place.x * 2.0f - 1.0f, 1.0f - place.y * 2.0f, depth, 1.0f};
            return Vector3{point.x, point.y, point.z} / point.w;
        };
        return (unproject(0.9f) - unproject(0.1f)).normalized();
    }
} // namespace star::editor
