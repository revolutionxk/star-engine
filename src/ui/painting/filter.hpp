#pragma once

#include <array>
#include <optional>

#include <RmlUi/Core/Types.h>

#include "star/math/math.hpp"

namespace star::ui {
    struct ColorMatrix {
        std::array<Vector4, 4> rows{Vector4{1.0f, 0.0f, 0.0f, 0.0f}, Vector4{0.0f, 1.0f, 0.0f, 0.0f},
                                    Vector4{0.0f, 0.0f, 1.0f, 0.0f}, Vector4{0.0f, 0.0f, 0.0f, 1.0f}};

        [[nodiscard]] ColorMatrix after(const ColorMatrix& first) const;
    };

    struct Filter {
        enum class Kind : u8 {
            Color,
            Blur,
            DropShadow,
            Mask,
            Blend
        };

        Kind kind{Kind::Color};
        ColorMatrix color{};
        f32 sigma{0.0f};
        Vector2 offset{};
        int picture{-1};
        int blend_mode{0};
    };

    [[nodiscard]] std::optional<Filter> make_filter(const Rml::String& name, const Rml::Dictionary& parameters);
} // namespace star::ui
