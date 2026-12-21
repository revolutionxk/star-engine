#include "star/resources/texture/mipmaps.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace star::resources {
    namespace detail {
        constexpr u32 CHANNELS = 4;
        constexpr u32 ALPHA = 3;
        constexpr u32 LINEAR_STEPS = 4095;

        struct GammaTables {
            std::array<f32, 256> to_linear{};
            std::array<u8, LINEAR_STEPS + 1> to_srgb{};

            GammaTables() {
                for (u32 i = 0; i < to_linear.size(); ++i) {
                    const f32 c = static_cast<f32>(i) / 255.0f;
                    to_linear[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
                }
                for (u32 i = 0; i < to_srgb.size(); ++i) {
                    const f32 c = static_cast<f32>(i) / static_cast<f32>(LINEAR_STEPS);
                    const f32 encoded = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
                    to_srgb[i] = static_cast<u8>(std::lround(encoded * 255.0f));
                }
            }
        };

        u8 average(const u8 a, const u8 b, const u8 c, const u8 d) noexcept {
            return static_cast<u8>((a + b + c + d + 2) / 4);
        }

        u8 average_srgb(const u8 a, const u8 b, const u8 c, const u8 d) {
            static const GammaTables tables;
            const auto& linear = tables.to_linear;
            const f32 mean = (linear[a] + linear[b] + linear[c] + linear[d]) * 0.25f;
            return tables.to_srgb[static_cast<u32>(mean * static_cast<f32>(LINEAR_STEPS) + 0.5f)];
        }
    } // namespace detail

    std::vector<u8> build_mip_chain(const std::span<const u8> rgba, u32 width, u32 height, const bool srgb) {
        std::vector chain(rgba.begin(), rgba.end());
        chain.reserve(rgba.size() + rgba.size() / 2 + detail::CHANNELS);

        std::size_t source = 0;
        while (width > 1 || height > 1) {
            const u32 next_width = std::max(1u, width / 2);
            const u32 next_height = std::max(1u, height / 2);
            const std::size_t target = chain.size();
            chain.resize(target + static_cast<std::size_t>(next_width) * next_height * detail::CHANNELS);

            const auto texel = [&](const u32 x, const u32 y) {
                const std::size_t row = std::min(y, height - 1);
                return chain.data() + source + (row * width + std::min(x, width - 1)) * detail::CHANNELS;
            };

            u8* out = chain.data() + target;
            for (u32 y = 0; y < next_height; ++y) {
                for (u32 x = 0; x < next_width; ++x) {
                    const u8* a = texel(x * 2, y * 2);
                    const u8* b = texel(x * 2 + 1, y * 2);
                    const u8* c = texel(x * 2, y * 2 + 1);
                    const u8* d = texel(x * 2 + 1, y * 2 + 1);
                    for (u32 i = 0; i < detail::CHANNELS; ++i) {
                        *out++ = srgb && i != detail::ALPHA ? detail::average_srgb(a[i], b[i], c[i], d[i])
                                                            : detail::average(a[i], b[i], c[i], d[i]);
                    }
                }
            }

            source = target;
            width = next_width;
            height = next_height;
        }
        return chain;
    }
} // namespace star::resources
