#pragma once

#include <cstddef>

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

    enum class TextureFormat : u8 {
        RGBA8,
        RGB8,
        BGRA8,
        R16F,
        RGBA16F,
        RGBA32F,
        D24S8
    };

    struct TextureDescriptor {
        u32 width{0};
        u32 height{0};
        u32 mip_levels{1};
        TextureFormat format{TextureFormat::RGBA8};
        const void* initial_data{nullptr};
        std::size_t size_in_bytes{0};
        TextureUsage usage{TextureUsage::Sampled};
        TextureWrap wrap{TextureWrap::Repeat};
        bool multisampled{false};
    };

    struct Texture;
} // namespace star::graphics
