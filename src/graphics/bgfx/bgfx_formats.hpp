#pragma once
#include <bgfx/bgfx.h>

#include "star/graphics/texture.hpp"

namespace star::graphics {
    [[nodiscard]] constexpr bool is_depth(const TextureFormat format) noexcept {
        return format == TextureFormat::D16 || format == TextureFormat::D24S8 || format == TextureFormat::D32F;
    }

    [[nodiscard]] constexpr bgfx::TextureFormat::Enum to_bgfx_format(const TextureFormat format) noexcept {
        switch (format) {
            case TextureFormat::RGBA8:
                return bgfx::TextureFormat::RGBA8;
            case TextureFormat::RGB8:
                return bgfx::TextureFormat::RGB8;
            case TextureFormat::BGRA8:
                return bgfx::TextureFormat::BGRA8;
            case TextureFormat::R8:
                return bgfx::TextureFormat::R8;
            case TextureFormat::RG8:
                return bgfx::TextureFormat::RG8;
            case TextureFormat::RGB10A2:
                return bgfx::TextureFormat::RGB10A2;
            case TextureFormat::RG11B10F:
                return bgfx::TextureFormat::RG11B10F;
            case TextureFormat::R16F:
                return bgfx::TextureFormat::R16F;
            case TextureFormat::RG16F:
                return bgfx::TextureFormat::RG16F;
            case TextureFormat::RGBA16F:
                return bgfx::TextureFormat::RGBA16F;
            case TextureFormat::R32F:
                return bgfx::TextureFormat::R32F;
            case TextureFormat::RG32F:
                return bgfx::TextureFormat::RG32F;
            case TextureFormat::RGBA32F:
                return bgfx::TextureFormat::RGBA32F;
            case TextureFormat::BC5:
                return bgfx::TextureFormat::BC5;
            case TextureFormat::BC7:
                return bgfx::TextureFormat::BC7;
            case TextureFormat::ASTC4x4:
                return bgfx::TextureFormat::ASTC4x4;
            case TextureFormat::ASTC6x6:
                return bgfx::TextureFormat::ASTC6x6;
            case TextureFormat::D16:
                return bgfx::TextureFormat::D16;
            case TextureFormat::D24S8:
                return bgfx::TextureFormat::D24S8;
            case TextureFormat::D32F:
                return bgfx::TextureFormat::D32F;
        }
        return bgfx::TextureFormat::Unknown;
    }
} // namespace star::graphics
