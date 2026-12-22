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
            const Vector2 position = target.position - shown.position;
            const Vector2 size = target.size - shown.size;
            const auto is_close = [](const Vector2& way) { return std::abs(way.x) < CLOSE && std::abs(way.y) < CLOSE; };
            if (share >= 1.0f || (is_close(position) && is_close(size)))
                jump();
            else
                shown = {shown.position + position * share, shown.size + size * share};
        }

        [[nodiscard]] bool is_settled() const {
            return shown == target;
        }
    };
} // namespace star::editor
