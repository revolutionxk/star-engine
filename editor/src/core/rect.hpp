#pragma once

#include "star/math/math.hpp"

namespace star::editor {
    struct Rect {
        Vector2 position{};
        Vector2 size{};

        bool operator==(const Rect&) const = default;

        [[nodiscard]] constexpr f32 right() const {
            return position.x + size.x;
        }

        [[nodiscard]] constexpr f32 bottom() const {
            return position.y + size.y;
        }

        [[nodiscard]] constexpr bool contains(const Vector2& point) const {
            return point.x >= position.x && point.y >= position.y && point.x < right() && point.y < bottom();
        }

        [[nodiscard]] constexpr Rect moved(const Vector2& offset) const {
            return {position + offset, size};
        }

        [[nodiscard]] constexpr Rect scaled(const f32 factor) const {
            return {position * factor, size * factor};
        }
    };
} // namespace star::editor
