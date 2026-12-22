#include "star/resources/raw_assets.hpp"

#include "star/resources/mesh/mesh.hpp"

namespace star::resources {
    std::unique_ptr<Mesh> to_mesh(RawMesh raw) {
        auto mesh = std::make_unique<Mesh>();
        mesh->vertices = std::move(raw.vertices);
        mesh->indices = std::move(raw.indices);
        return mesh;
    }

    std::unique_ptr<Texture> to_texture(RawTexture raw) {
        auto texture = std::make_unique<Texture>();
        texture->desc.width = raw.width;
        texture->desc.height = raw.height;
        texture->desc.format = raw.format;
        texture->desc.use = raw.use;
        texture->desc.mipmapped = true;
        texture->data = std::move(raw.pixels);
        return texture;
    }
} // namespace star::resources
