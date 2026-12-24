#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "star/core/types.hpp"

namespace star::graphics {
    enum class TextureUsage : u8 {
        Sampled,
        RenderTarget
    };

    enum class TextureWrap : u8 {
        Repeat,
        Clamp,
        Panorama
    };

    enum class BlockFamily : u8 {
        Desktop,
        Mobile
    };

    enum class TextureFormat : u8 {
        RGBA8,
        RGB8,
        BGRA8,
        R8,
        RG8,
        RGB10A2,
        RG11B10F,
        R16F,
        RG16F,
        RGBA16F,
        R32F,
        RG32F,
        RGBA32F,
        BC5,
        BC7,
        ASTC4x4,
        ASTC6x6,
        D16,
        D24S8,
        D32F
    };

    enum class Sampling : u8 {
        AsCreated,
        Point,
        Compare
    };

    struct TextureDescriptor {
        u32 width{0};
        u32 height{0};
        u32 depth{1};
        u32 layers{1};
        u32 mip_levels{1};
        TextureFormat format{TextureFormat::RGBA8};
        const void* initial_data{nullptr};
        std::size_t size_in_bytes{0};
        TextureUsage usage{TextureUsage::Sampled};
        TextureWrap wrap{TextureWrap::Repeat};
        bool multisampled{false};
        bool is_srgb{false};
        bool is_written_by_compute{false};
        bool is_pixelated{false};
        std::string name{};
    };

    [[nodiscard]] u32 block_side(TextureFormat format) noexcept;
    [[nodiscard]] std::size_t bytes_of_level(u32 width, u32 height, TextureFormat format);
    [[nodiscard]] u64 bytes_of(const TextureDescriptor& descriptor);
    [[nodiscard]] std::string_view name_of(TextureFormat format);

    struct Texture;
} // namespace star::graphics
