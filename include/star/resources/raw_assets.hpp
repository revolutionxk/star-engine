#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

#include "star/core/types.hpp"
#include "star/graphics/shader.hpp"
#include "star/graphics/vertex.hpp"
#include "star/math/math.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/mesh/mesh_levels.hpp"
#include "star/resources/mesh/morph.hpp"
#include "star/resources/mesh/skin.hpp"
#include "star/resources/rig/rig.hpp"
#include "star/resources/shader/shader.hpp"
#include "star/resources/texture/texture.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    struct Mesh;

    struct RawTexture {
        std::string name;
        u32 width{0};
        u32 height{0};
        graphics::TextureFormat format{graphics::TextureFormat::RGBA8};
        TextureUse use{TextureUse::Color};
        std::vector<u8> pixels;
        Vector4 average{1.0f, 1.0f, 1.0f, 1.0f};
    };

    struct RawMaterial {
        std::string name;
        Vector4 albedo_color{1.0f, 1.0f, 1.0f, 1.0f};
        Vector4 emissive_color{0.0f, 0.0f, 0.0f, 1.0f};
        f32 emissive_strength{1.0f};
        f32 metallic{0.0f};
        f32 roughness{0.5f};
        f32 normal_scale{1.0f};
        f32 occlusion_strength{1.0f};
        f32 clearcoat{0.0f};
        f32 clearcoat_roughness{0.05f};
        Vector4 sheen_color{1.0f, 1.0f, 1.0f, 1.0f};
        f32 sheen{0.0f};
        Vector4 subsurface_color{1.0f, 0.35f, 0.2f, 1.0f};
        f32 subsurface{0.0f};
        f32 transmission{0.0f};
        f32 refraction{0.2f};
        AlphaMode alpha_mode{AlphaMode::Opaque};
        f32 alpha_cutoff{0.5f};
        bool double_sided{false};
        i32 albedo_texture{-1};
        i32 normal_texture{-1};
        i32 metallic_roughness_texture{-1};
        i32 occlusion_texture{-1};
        i32 emissive_texture{-1};
    };

    struct RawMesh {
        std::string name;
        std::vector<graphics::Vertex> vertices;
        std::vector<u32> indices;
        CoarseMesh coarse;
        Skin skin;
        std::vector<Morph> morphs;
    };

    struct RawShader {
        struct Program {
            std::vector<u8> vertex;
            std::vector<u8> fragment;
        };

        struct Variant {
            graphics::ShaderLanguage language{graphics::ShaderLanguage::None};
            std::array<Program, SHADER_PASS_COUNT> programs;
        };

        std::string name;
        ShaderKind kind{ShaderKind::Surface};
        std::vector<ShaderParameter> parameters;
        std::vector<Variant> variants;
    };

    struct ModelPrimitive {
        u32 mesh{0};
        i32 material{-1};
    };

    struct ModelNode {
        std::string name;
        Vector3 position{0.0f, 0.0f, 0.0f};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        Vector3 scale{1.0f, 1.0f, 1.0f};
        std::vector<ModelPrimitive> primitives;
        std::vector<u32> children;
        bool is_joint{false};
        bool has_skin{false};
    };

    struct RawModel {
        std::string name;
        std::filesystem::path source_path;
        std::vector<RawTexture> textures;
        std::vector<RawMaterial> materials;
        std::vector<RawMesh> meshes;
        std::vector<Rig> rigs;
        std::vector<ModelNode> nodes;
        std::vector<u32> roots;
    };

    void compile_ahead(const graphics::Device& device, const RawShader& shader);

    [[nodiscard]] Mesh to_mesh(RawMesh raw);
    [[nodiscard]] Texture to_texture(RawTexture raw);
} // namespace star::resources
