#pragma once

#include "star/math/math.hpp"

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::ui {
    struct Screen {
        platform::Window* window{nullptr};
        Vector2 origin{};
        Vector2 size{};
        f32 scale{1.0f};

        [[nodiscard]] Vector2 to_window(const Vector2& pixel) const {
            return (pixel - origin) * scale;
        }

        [[nodiscard]] Vector2 from_window(const Vector2& pixel) const {
            return pixel / scale + origin;
        }

        [[nodiscard]] bool contains(const Vector2& pixel) const {
            return pixel.x >= origin.x && pixel.y >= origin.y && pixel.x < origin.x + size.x &&
                   pixel.y < origin.y + size.y;
        }
    };
} // namespace star::ui
