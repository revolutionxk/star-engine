#pragma once

#include <bit>

#include "star/core/types.hpp"

namespace star::math {
    [[nodiscard]] constexpr u16 to_half(const f32 value) noexcept {
        const u32 bits = std::bit_cast<u32>(value);
        const u32 sign = bits >> 16 & 0x8000u;
        const u32 size = bits & 0x7fffffffu;
        if (size > 0x7f800000u)
            return static_cast<u16>(sign | 0x7e00u);
        if (size >= 0x477ff000u)
            return static_cast<u16>(sign | 0x7bffu);
        if (size < 0x38800000u) {
            const f32 lifted = std::bit_cast<f32>(size) + 0.5f;
            return static_cast<u16>(sign | (std::bit_cast<u32>(lifted) - 0x3f000000u));
        }
        return static_cast<u16>(sign | (size - 0x38000000u + 0x00001000u) >> 13);
    }

    [[nodiscard]] constexpr f32 from_half(const u16 value) noexcept {
        const u32 sign = static_cast<u32>(value & 0x8000u) << 16;
        const u32 size = static_cast<u32>(value & 0x7fffu) << 13;
        const f32 scaled = std::bit_cast<f32>(size) * std::bit_cast<f32>(0x77800000u);
        return std::bit_cast<f32>(sign | std::bit_cast<u32>(scaled));
    }
} // namespace star::math
