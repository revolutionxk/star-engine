#pragma once

#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/texture.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    enum class TextureUse : u8 {
        Color,
        Data,
        Normal,
        Environment,
        Table
    };

    struct Texture {
        u32 width{0};
        u32 height{0};
        u32 mip_levels{1};
        graphics::TextureFormat format{graphics::TextureFormat::RGBA8};
        TextureUse use{TextureUse::Color};
        std::vector<u8> pixels;
        Vector4 average{1.0f, 1.0f, 1.0f, 1.0f};
        Handle<graphics::Texture> handle;
    };
} // namespace star::resources
