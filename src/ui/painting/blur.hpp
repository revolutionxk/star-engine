#pragma once

#include <array>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::ui {
    struct BlurKernel {
        static constexpr std::size_t PAIRS = 3;

        std::array<Vector4, PAIRS + 1> taps{};
    };

    [[nodiscard]] u32 blur_level(f32 sigma);
    [[nodiscard]] BlurKernel blur_kernel(f32 sigma, u32 level);
} // namespace star::ui
