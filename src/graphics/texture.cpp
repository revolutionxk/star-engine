#include "star/graphics/texture.hpp"

#include <algorithm>

namespace star::graphics {
    constexpr u32 SAMPLES_AND_RESOLVED = 4 + 1;

    static std::size_t bytes_of_texel(const TextureFormat format) {
        switch (format) {
            case TextureFormat::R8:
                return 1;
            case TextureFormat::RG8:
            case TextureFormat::R16F:
            case TextureFormat::D16:
                return 2;
            case TextureFormat::RGBA16F:
            case TextureFormat::RG32F:
                return 8;
            case TextureFormat::RGBA32F:
                return 16;
            default:
                return 4;
        }
    }

    std::size_t bytes_of_level(const u32 width, const u32 height, const TextureFormat format) {
        if (format == TextureFormat::BC5 || format == TextureFormat::BC7)
            return static_cast<std::size_t>((width + 3) / 4) * ((height + 3) / 4) * 16;
        return static_cast<std::size_t>(width) * height * bytes_of_texel(format);
    }

    u64 bytes_of(const TextureDescriptor& descriptor) {
        u64 bytes = 0;
        for (u32 level = 0; level < std::max(descriptor.mip_levels, 1u); ++level)
            bytes += static_cast<u64>(bytes_of_level(std::max(descriptor.width >> level, 1u),
                                                     std::max(descriptor.height >> level, 1u), descriptor.format)) *
                     std::max(descriptor.depth >> level, 1u) * descriptor.layers;
        return descriptor.multisampled ? bytes * SAMPLES_AND_RESOLVED : bytes;
    }

    std::string_view name_of(const TextureFormat format) {
        switch (format) {
            case TextureFormat::RGBA8:
                return "RGBA8";
            case TextureFormat::RGB8:
                return "RGB8";
            case TextureFormat::BGRA8:
                return "BGRA8";
            case TextureFormat::R8:
                return "R8";
            case TextureFormat::RG8:
                return "RG8";
            case TextureFormat::RGB10A2:
                return "RGB10A2";
            case TextureFormat::RG11B10F:
                return "RG11B10F";
            case TextureFormat::R16F:
                return "R16F";
            case TextureFormat::RG16F:
                return "RG16F";
            case TextureFormat::RGBA16F:
                return "RGBA16F";
            case TextureFormat::R32F:
                return "R32F";
            case TextureFormat::RG32F:
                return "RG32F";
            case TextureFormat::RGBA32F:
                return "RGBA32F";
            case TextureFormat::BC5:
                return "BC5";
            case TextureFormat::BC7:
                return "BC7";
            case TextureFormat::D16:
                return "D16";
            case TextureFormat::D24S8:
                return "D24S8";
            case TextureFormat::D32F:
                return "D32F";
        }
        return "";
    }
} // namespace star::graphics
