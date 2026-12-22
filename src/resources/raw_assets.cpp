#include "star/resources/raw_assets.hpp"

#include <cmath>
#include <span>

#include "star/resources/mesh/mesh.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    static f32 to_linear(const f32 c) {
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }

    static Vector4 average_of(const RawTexture& texture) {
        if (texture.format != graphics::TextureFormat::RGBA8 || texture.pixels.size() < 4)
            return {1.0f, 1.0f, 1.0f, 1.0f};
        const auto last = std::span{texture.pixels}.last<4>();
        const auto channel = [&](const std::size_t index) {
            const f32 value = static_cast<f32>(last[index]) / 255.0f;
            return texture.use == TextureUse::Color ? to_linear(value) : value;
        };
        return {channel(0), channel(1), channel(2), static_cast<f32>(last[3]) / 255.0f};
    }

    Mesh to_mesh(RawMesh raw) {
        return {.vertices = std::move(raw.vertices), .indices = std::move(raw.indices)};
    }

    Texture to_texture(RawTexture raw) {
        const Vector4 average = average_of(raw);
        return {
            .width = raw.width,
            .height = raw.height,
            .mip_levels = mip_count(raw.width, raw.height),
            .format = raw.format,
            .use = raw.use,
            .pixels = std::move(raw.pixels),
            .average = average,
        };
    }
} // namespace star::resources
