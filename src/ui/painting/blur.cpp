#include "blur.hpp"

#include <algorithm>
#include <cmath>

namespace star::ui {
    constexpr f32 WIDEST_SIGMA = 2.5f;
    constexpr u32 DEEPEST_LEVEL = 6;

    u32 blur_level(const f32 sigma) {
        u32 level = 0;
        while (level < DEEPEST_LEVEL && sigma > WIDEST_SIGMA * static_cast<f32>(1u << level))
            ++level;
        return level;
    }

    BlurKernel blur_kernel(const f32 sigma, const u32 level) {
        const f32 shrink = 1.0f / static_cast<f32>(1u << level);
        const f32 halving = (1.0f - shrink * shrink) / 12.0f;
        const f32 enlarging = level > 0 ? 1.0f / 6.0f : 0.0f;
        const f32 variance = std::max(sigma * sigma * shrink * shrink - halving - enlarging, 0.01f);
        const auto weight = [variance](const f32 distance) {
            return std::exp(-distance * distance / (2.0f * variance));
        };

        BlurKernel kernel;
        kernel.taps[0] = {0.0f, weight(0.0f), 0.0f, 0.0f};
        f32 total = kernel.taps[0].y;
        for (std::size_t pair = 1; pair <= BlurKernel::PAIRS; ++pair) {
            const auto near_texel = static_cast<f32>(pair * 2 - 1);
            const f32 near_weight = weight(near_texel);
            const f32 both = std::max(near_weight + weight(near_texel + 1.0f), 1e-12f);
            kernel.taps[pair] = {near_texel + (both - near_weight) / both, both, 0.0f, 0.0f};
            total += both * 2.0f;
        }
        for (auto& tap : kernel.taps)
            tap.y /= total;
        return kernel;
    }
} // namespace star::ui
