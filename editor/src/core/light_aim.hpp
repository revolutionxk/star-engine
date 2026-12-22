#pragma once

#include <optional>

#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::editor {
    [[nodiscard]] bool is_aimed_light(const ecs::Entity& entity);
    [[nodiscard]] Vector3 light_direction(const ecs::Entity& entity);
    void aim_light(const ecs::Entity& entity, const Vector3& world_direction);

    [[nodiscard]] Vector2 sky_angles_of(const Vector3& light_direction);
    [[nodiscard]] Vector3 light_direction_of(const Vector2& sky_angles);

    [[nodiscard]] std::optional<Vector2> place_in_view(const Matrix4& view_projection, const Vector3& sky_direction);
    [[nodiscard]] Vector3 sky_direction_at(const Matrix4& view_projection, const Vector2& place);
} // namespace star::editor
