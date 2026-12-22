#pragma once

#include <optional>

#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::editor {
    void aim(const ecs::Entity& entity, const Vector3& world_direction);

    [[nodiscard]] std::optional<Vector2> place_in_view(const Matrix4& view_projection, const Vector3& sky_direction);
    [[nodiscard]] Vector3 sky_direction_at(const Matrix4& view_projection, const Vector2& place);
} // namespace star::editor
