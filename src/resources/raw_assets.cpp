#include "star/resources/raw_assets.hpp"

#include "star/graphics/device.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    void compile_ahead(const graphics::Device& device, const RawShader& shader) {
        for (const auto& variant : shader.variants)
            for (const auto& [vertex, fragment] : variant.programs) {
                device.compile_ahead(vertex);
                device.compile_ahead(fragment);
            }
    }

    Mesh to_mesh(RawMesh raw) {
        return {.vertices = std::move(raw.vertices),
                .indices = std::move(raw.indices),
                .coarse = std::move(raw.coarse),
                .skin = std::move(raw.skin),
                .morphs = std::move(raw.morphs)};
    }

    Texture to_texture(RawTexture raw) {
        return {
            .width = raw.width,
            .height = raw.height,
            .mip_levels = mip_count(raw.width, raw.height),
            .format = raw.format,
            .use = raw.use,
            .pixels = std::move(raw.pixels),
            .average = raw.average,
        };
    }
} // namespace star::resources
