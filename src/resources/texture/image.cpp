#include "star/resources/texture/image.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include <stb_image.h>

#include "star/math/half.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    constexpr int CHANNELS = 4;
    constexpr int MAX_ENVIRONMENT_WIDTH = 2048;

    template<typename T>
    using Pixels = std::unique_ptr<T, decltype(&stbi_image_free)>;

    static std::vector<f32> halve(const std::vector<f32>& source, const int width, const int height) {
        const int next_width = std::max(1, width / 2);
        const int next_height = std::max(1, height / 2);
        const auto texel = [&](const int x, const int y, const int channel) {
            const std::size_t row = std::min(y, height - 1);
            return source[(row * width + std::min(x, width - 1)) * CHANNELS + channel];
        };

        std::vector<f32> result;
        result.reserve(static_cast<std::size_t>(next_width) * next_height * CHANNELS);
        for (int y = 0; y < next_height; ++y)
            for (int x = 0; x < next_width; ++x)
                for (int c = 0; c < CHANNELS; ++c)
                    result.push_back((texel(x * 2, y * 2, c) + texel(x * 2 + 1, y * 2, c) + texel(x * 2, y * 2 + 1, c) +
                                      texel(x * 2 + 1, y * 2 + 1, c)) *
                                     0.25f);
        return result;
    }

    static Result<RawTexture, AssetError> decode_environment(const std::span<const u8> bytes) {
        int width = 0;
        int height = 0;
        int channels = 0;
        const Pixels<float> pixels{
            stbi_loadf_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, CHANNELS),
            &stbi_image_free};
        if (!pixels)
            return fail(AssetError::Malformed, {}, stbi_failure_reason());

        std::vector level(pixels.get(), pixels.get() + static_cast<std::size_t>(width) * height * CHANNELS);
        const auto shrink = [&] {
            level = halve(level, width, height);
            width = std::max(1, width / 2);
            height = std::max(1, height / 2);
        };
        while (width > MAX_ENVIRONMENT_WIDTH)
            shrink();

        RawTexture texture{.width = static_cast<u32>(width),
                           .height = static_cast<u32>(height),
                           .format = graphics::TextureFormat::RGBA16F,
                           .use = TextureUse::Environment};
        texture.pixels.reserve(mip_chain_size(texture.width, texture.height, texture.format));
        std::vector<u16> halves;
        while (true) {
            halves.resize(level.size());
            std::ranges::transform(level, halves.begin(), math::to_half);
            const auto* first = reinterpret_cast<const u8*>(halves.data());
            texture.pixels.insert(texture.pixels.end(), first, first + halves.size() * sizeof(u16));
            if (width == 1 && height == 1)
                return texture;
            shrink();
        }
    }

    static Vector4 average_of(const RawTexture& texture) {
        const auto last = std::span{texture.pixels}.last<CHANNELS>();
        const auto channel = [&](const std::size_t index) {
            const f32 value = static_cast<f32>(last[index]) / 255.0f;
            if (texture.use != TextureUse::Color)
                return value;
            return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
        };
        return {channel(0), channel(1), channel(2), static_cast<f32>(last[3]) / 255.0f};
    }

    Result<RawTexture, AssetError> decode_image(const std::span<const u8> bytes, const TextureUse use) {
        if (use == TextureUse::Environment)
            return decode_environment(bytes);

        int width = 0;
        int height = 0;
        int channels = 0;
        const Pixels<stbi_uc> pixels{
            stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, CHANNELS),
            &stbi_image_free};
        if (!pixels)
            return fail(AssetError::Malformed, {}, stbi_failure_reason());

        RawTexture texture{.width = static_cast<u32>(width), .height = static_cast<u32>(height), .use = use};
        texture.pixels = build_mip_chain({pixels.get(), static_cast<std::size_t>(width) * height * CHANNELS},
                                         texture.width, texture.height, use == TextureUse::Color);
        texture.average = average_of(texture);
        return texture;
    }
} // namespace star::resources
