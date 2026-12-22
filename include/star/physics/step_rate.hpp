#pragma once

#include <algorithm>

#include "star/core/types.hpp"

namespace star::physics {
    inline constexpr u32 DEFAULT_STEP_RATE = 60;
    inline constexpr u32 SLOWEST_STEP_RATE = 10;
    inline constexpr u32 FASTEST_STEP_RATE = 240;

    [[nodiscard]] constexpr u32 usable_step_rate(const u32 steps_per_second) noexcept {
        return std::clamp(steps_per_second, SLOWEST_STEP_RATE, FASTEST_STEP_RATE);
    }
} // namespace star::physics
