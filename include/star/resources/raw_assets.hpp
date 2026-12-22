#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "star/core/types.hpp"
#include "star/graphics/vertex.hpp"
#include "star/math/math.hpp"
#include "star/resources/texture/texture.hpp"

namespace star::resources {
    struct Mesh;

    struct RawTexture {
        std::string name;
        u32 width{0};
        u32 height{0};
        TextureFormat format{TextureFormat::RGBA8};
        TextureUse use{TextureUse::Color};
        std::vector<u8> pixels;
    };

    struct RawMaterial {
        std::string name;
        Vector4 albedo_color{1.0f, 1.0f, 1.0f, 1.0f};
        Vector4 emissive_color{0.0f, 0.0f, 0.0f, 1.0f};
        f32 metallic{0.0f};
        f32 roughness{0.5f};
        i32 albedo_texture{-1};
        i32 normal_texture{-1};
        i32 metallic_roughness_texture{-1};
        i32 emissive_texture{-1};
    };

    struct RawMesh {
        std::string name;
        std::vector<graphics::Vertex> vertices;
        std::vector<u32> indices;
    };

    struct RawPrimitive {
        i32 mesh{-1};
        i32 material{-1};
    };

    struct RawNode {
        std::string name;
        Vector3 position{0.0f, 0.0f, 0.0f};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        Vector3 scale{1.0f, 1.0f, 1.0f};
        std::vector<RawPrimitive> primitives;
        std::vector<u32> children;
    };

    struct RawModel {
        std::string name;
        std::filesystem::path source_path;
        std::vector<RawTexture> textures;
        std::vector<RawMaterial> materials;
        std::vector<RawMesh> meshes;
        std::vector<RawNode> nodes;
        std::vector<u32> roots;
        bool ok{false};
    };

    [[nodiscard]] std::unique_ptr<Mesh> to_mesh(RawMesh raw);
    [[nodiscard]] std::unique_ptr<Texture> to_texture(RawTexture raw);
} // namespace star::resources
