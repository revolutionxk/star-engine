#include "light_aim.hpp"

#include <algorithm>
#include <cmath>

#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/light.hpp"

namespace star::editor {
    bool is_aimed_light(const ecs::Entity& entity) {
        const auto* light = entity.is_valid() ? entity.get<components::Light>() : nullptr;
        return light && light->type != components::Light::Type::Point;
    }

    static Quaternion parent_rotation(const ecs::Entity& entity) {
        const auto parent = entity.parent();
        return parent.is_valid() ? ecs::world_rotation(parent) : Quaternion::identity();
    }

    Vector3 light_direction(const ecs::Entity& entity) {
        const auto& direction = entity.get<components::Light>()->direction;
        const auto unit = direction.length() > 1e-3f ? direction.normalized() : Vector3{0.0f, -1.0f, 0.0f};
        return parent_rotation(entity) * unit;
    }

    void aim_light(const ecs::Entity& entity, const Vector3& world_direction) {
        entity.get_mut<components::Light>()->direction =
            (parent_rotation(entity).inverse() * world_direction).normalized();
    }

    Vector2 sky_angles_of(const Vector3& direction) {
        return {std::asin(std::clamp(-direction.y, -1.0f, 1.0f)) * math::Constantsf::rad_to_deg,
                std::atan2(-direction.x, -direction.z) * math::Constantsf::rad_to_deg};
    }

    Vector3 light_direction_of(const Vector2& angles) {
        const f32 height = radians(angles.x);
        const f32 heading = radians(angles.y);
        return -Vector3{std::cos(height) * std::sin(heading), std::sin(height), std::cos(height) * std::cos(heading)};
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
