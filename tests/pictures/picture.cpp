#include "picture.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image.h>
#include <stb_image_write.h>

namespace star::pictures {
    constexpr int CHANNELS = 3;
    constexpr int JPEG_QUALITY = 95;
    constexpr u32 BLOCK = 3;
    constexpr f32 VISIBLE = 10.0f;
    constexpr f32 MOST_CHANGED = 0.005f;
    constexpr f32 MOST_AVERAGE = 1.5f;

    std::optional<Picture> Picture::open(const std::filesystem::path& file) {
        int width = 0;
        int height = 0;
        int channels = 0;
        auto* read = stbi_load(file.string().c_str(), &width, &height, &channels, CHANNELS);
        if (!read)
            return std::nullopt;
        Picture picture{static_cast<u32>(width), static_cast<u32>(height), {read, read + width * height * CHANNELS}};
        stbi_image_free(read);
        return picture;
    }

    bool Picture::save(const std::filesystem::path& file) const {
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        return stbi_write_jpg(file.string().c_str(), static_cast<int>(width), static_cast<int>(height), CHANNELS,
                              pixels.data(), JPEG_QUALITY) != 0;
    }

    bool Comparison::is_close() const noexcept {
        return changed <= MOST_CHANGED && average <= MOST_AVERAGE;
    }

    static f32 block_average(const Picture& picture, const u32 left, const u32 top, const int channel) {
        u32 sum = 0;
        for (u32 y = top; y < top + BLOCK; ++y)
            for (u32 x = left; x < left + BLOCK; ++x)
                sum += picture.pixels[(std::size_t{y} * picture.width + x) * CHANNELS + channel];
        return static_cast<f32>(sum) / (BLOCK * BLOCK);
    }

    std::optional<Comparison> compare(const Picture& drawn, const Picture& reference) {
        if (drawn.width != reference.width || drawn.height != reference.height)
            return std::nullopt;

        const u32 columns = drawn.width / BLOCK;
        const u32 rows = drawn.height / BLOCK;
        Comparison result{.difference = {columns, rows, std::vector<u8>(std::size_t{columns} * rows * CHANNELS)}};
        for (u32 row = 0; row < rows; ++row)
            for (u32 column = 0; column < columns; ++column) {
                f32 most = 0.0f;
                for (int channel = 0; channel < CHANNELS; ++channel)
                    most = std::max(most, std::abs(block_average(drawn, column * BLOCK, row * BLOCK, channel) -
                                                   block_average(reference, column * BLOCK, row * BLOCK, channel)));
                result.average += most;
                result.changed += most > VISIBLE ? 1.0f : 0.0f;
                const auto shown = static_cast<u8>(std::min(most * 6.0f, 255.0f));
                std::ranges::fill(std::span{result.difference.pixels}.subspan(
                                      (std::size_t{row} * columns + column) * CHANNELS, CHANNELS),
                                  shown);
            }
        const auto count = static_cast<f32>(columns * rows);
        result.average /= count;
        result.changed /= count;
        return result;
    }
} // namespace star::pictures
