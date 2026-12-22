#include "star/resources/texture/mipmaps.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace star::resources {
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

    static const GammaTables& gamma_tables() {
        static const GammaTables tables;
        return tables;
    }

    struct Footprint {
        std::array<u32, 3> texel{};
        std::array<f32, 3> weight{};
        u32 count{0};
    };

    static Footprint footprint(const u32 index, const u32 size) {
        if (size == 1)
            return {{0}, {1.0f}, 1};
        if (size % 2 == 0)
            return {{index * 2, index * 2 + 1}, {0.5f, 0.5f}, 2};

        const f32 total = static_cast<f32>(size);
        const u32 half = size / 2;
        return {{index * 2, index * 2 + 1, index * 2 + 2},
                {static_cast<f32>(half - index) / total, static_cast<f32>(half) / total,
                 static_cast<f32>(index + 1) / total},
                3};
    }

    u32 mip_count(const u32 width, const u32 height) {
        return static_cast<u32>(std::bit_width(std::max(width, height)));
    }

    std::size_t level_size(const u32 width, const u32 height, const graphics::TextureFormat format) {
        using graphics::TextureFormat;
        const std::size_t texels = static_cast<std::size_t>(width) * height;
        switch (format) {
            case TextureFormat::BC5:
            case TextureFormat::BC7:
                return static_cast<std::size_t>((width + 3) / 4) * ((height + 3) / 4) * 16;
            case TextureFormat::RGBA16F:
                return texels * 8;
            case TextureFormat::RGBA32F:
                return texels * 16;
            default:
                return texels * 4;
        }
    }

    std::size_t mip_chain_size(u32 width, u32 height, const graphics::TextureFormat format) {
        std::size_t bytes = level_size(width, height, format);
        while (width > 1 || height > 1) {
            width = std::max(1u, width / 2);
            height = std::max(1u, height / 2);
            bytes += level_size(width, height, format);
        }
        return bytes;
    }

    std::vector<u8> build_mip_chain(const std::span<const u8> rgba, u32 width, u32 height, const bool srgb) {
        std::vector chain(rgba.begin(), rgba.end());
        chain.reserve(mip_chain_size(width, height, graphics::TextureFormat::RGBA8));

        const auto& gamma = gamma_tables();
        const auto is_encoded = [srgb](const u32 channel) { return srgb && channel != ALPHA; };
        const auto decode = [&](const u8 value, const u32 channel) {
            return is_encoded(channel) ? gamma.to_linear[value] : static_cast<f32>(value);
        };
        const auto encode = [&](const f32 value, const u32 channel) {
            return is_encoded(channel) ? gamma.to_srgb[static_cast<u32>(value * LINEAR_STEPS + 0.5f)]
                                       : static_cast<u8>(value + 0.5f);
        };

        std::size_t source = 0;
        while (width > 1 || height > 1) {
            const u32 next_width = std::max(1u, width / 2);
            const u32 next_height = std::max(1u, height / 2);
            const std::size_t target = chain.size();
            chain.resize(target + static_cast<std::size_t>(next_width) * next_height * CHANNELS);

            std::vector<Footprint> columns(next_width);
            for (u32 x = 0; x < next_width; ++x)
                columns[x] = footprint(x, width);

            for (u32 y = 0; y < next_height; ++y) {
                const Footprint rows = footprint(y, height);
                u8* out = chain.data() + target + static_cast<std::size_t>(y) * next_width * CHANNELS;

                for (u32 x = 0; x < next_width; ++x, out += CHANNELS) {
                    const Footprint& column = columns[x];
                    std::array<f32, CHANNELS> sum{};
                    for (u32 j = 0; j < rows.count; ++j) {
                        const u8* row =
                            chain.data() + source + static_cast<std::size_t>(rows.texel[j]) * width * CHANNELS;
                        for (u32 i = 0; i < column.count; ++i) {
                            const u8* texel = row + column.texel[i] * CHANNELS;
                            const f32 weight = rows.weight[j] * column.weight[i];
                            for (u32 c = 0; c < CHANNELS; ++c)
                                sum[c] += weight * decode(texel[c], c);
                        }
                    }
                    for (u32 c = 0; c < CHANNELS; ++c)
                        out[c] = encode(sum[c], c);
                }
            }

            source = target;
            width = next_width;
            height = next_height;
        }
        return chain;
    }
} // namespace star::resources
