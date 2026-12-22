#pragma once

#include <cmath>

#include "../core/rect.hpp"

namespace star::editor {
    struct Glide {
        Rect shown{};
        Rect target{};

        void jump() {
            shown = target;
        }

        void step(const f32 share) {
            constexpr f32 CLOSE = 0.4f;
            constexpr f32 OTHER_WINDOW = 6000.0f;
            const Vector2 position = target.position - shown.position;
            const Vector2 size = target.size - shown.size;
            const auto is_close = [](const Vector2& way) { return std::abs(way.x) < CLOSE && std::abs(way.y) < CLOSE; };
            const bool has_left = std::abs(position.x) > OTHER_WINDOW;
            if (share >= 1.0f || has_left || (is_close(position) && is_close(size)))
                jump();
            else
                shown = {shown.position + position * share, shown.size + size * share};
        }
    };
} // namespace star::editor
