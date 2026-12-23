#pragma once

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/resources/shader/shader.hpp"

namespace star::resources {
    enum class AlphaMode : u8 {
        Opaque,
        Mask,
        Blend
    };

    struct Material {
        Handle<Shader> shader{};
        Handle<Texture> albedo_texture{};
        Handle<Texture> normal_texture{};
        Handle<Texture> metallic_roughness_texture{};
        Handle<Texture> occlusion_texture{};
        Handle<Texture> emissive_texture{};

        Vector4 albedo_color{1.0f, 1.0f, 1.0f, 1.0f};
        Vector4 emissive_color{0.0f, 0.0f, 0.0f, 0.0f};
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

        ShaderInputs inputs;
    };
} // namespace star::resources
