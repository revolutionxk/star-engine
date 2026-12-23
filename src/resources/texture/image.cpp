#include "star/resources/texture/image.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include <stb_image.h>

#include "star/math/half.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    constexpr int CHANNELS = 4;
    constexpr int MAX_ENVIRONMENT_WIDTH = 2048;
    constexpr int LARGEST_TABLE = 64;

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

    static RawTexture half_floats(std::vector<f32> level, int width, int height, const TextureUse use) {
        const auto shrink = [&] {
            level = halve(level, width, height);
            width = std::max(1, width / 2);
            height = std::max(1, height / 2);
        };
        while (use == TextureUse::Environment && width > MAX_ENVIRONMENT_WIDTH)
            shrink();

        RawTexture texture{.width = static_cast<u32>(width),
                           .height = static_cast<u32>(height),
                           .format = graphics::TextureFormat::RGBA16F,
                           .use = use};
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

    static Result<RawTexture, AssetError> decode_environment(const std::span<const u8> bytes) {
        int width = 0;
        int height = 0;
        int channels = 0;
        const Pixels<float> pixels{
            stbi_loadf_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, CHANNELS),
            &stbi_image_free};
        if (!pixels)
            return fail(AssetError::Malformed, {}, stbi_failure_reason());

        return half_floats({pixels.get(), pixels.get() + static_cast<std::size_t>(width) * height * CHANNELS}, width,
                           height, TextureUse::Environment);
    }

    static std::optional<std::vector<f32>> read_cube(const std::string_view text, int& size) {
        std::istringstream lines{std::string{text}};
        std::vector<Vector3> colors;
        size = 0;
        for (std::string line; std::getline(lines, line);) {
            std::istringstream words{line};
            if (line.starts_with("LUT_3D_SIZE")) {
                std::string name;
                words >> name >> size;
                continue;
            }
            if (Vector3 color; words >> color.x >> color.y >> color.z)
                colors.push_back(color);
        }
        if (size < 2 || size > LARGEST_TABLE || colors.size() != static_cast<std::size_t>(size) * size * size)
            return std::nullopt;
        std::vector<f32> level;
        level.reserve(colors.size() * CHANNELS);
        for (int green = 0; green < size; ++green)
            for (int blue = 0; blue < size; ++blue)
                for (int red = 0; red < size; ++red) {
                    const auto& color = colors[static_cast<std::size_t>((blue * size + green) * size + red)];
                    level.insert(level.end(), {color.x, color.y, color.z, 1.0f});
                }
        return level;
    }

    static Result<RawTexture, AssetError> decode_table(const std::span<const u8> bytes) {
        int size = 0;
        const std::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
        if (text.contains("LUT_3D_SIZE")) {
            if (auto level = read_cube(text, size))
                return half_floats(std::move(*level), size * size, size, TextureUse::Table);
            return fail(AssetError::Malformed, {}, "it is not a color table of up to 64 steps");
        }

        int width = 0;
        int height = 0;
        int channels = 0;
        const Pixels<stbi_uc> pixels{
            stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, CHANNELS),
            &stbi_image_free};
        if (!pixels || width != height * height)
            return fail(AssetError::Malformed, {},
                        pixels ? "a color table is a row of squares, such as 1024 by 32" : stbi_failure_reason());
        std::vector<f32> level;
        for (const auto value : std::span{pixels.get(), static_cast<std::size_t>(width) * height * CHANNELS})
            level.push_back(static_cast<f32>(value) / 255.0f);
        return half_floats(std::move(level), width, height, TextureUse::Table);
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
        if (use == TextureUse::Table)
            return decode_table(bytes);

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
