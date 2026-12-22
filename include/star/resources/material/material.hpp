#pragma once

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/pipeline_state.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Shader;
    struct Texture;

    struct Material {
        Handle<Shader> shader{};
        Handle<Texture> albedo_texture{};
        Handle<Texture> normal_texture{};
        Handle<Texture> metallic_roughness_texture{};
        Handle<Texture> emissive_texture{};

        Vector4 albedo_color{1.0f, 1.0f, 1.0f, 1.0f};
        Vector4 emissive_color{0.0f, 0.0f, 0.0f, 0.0f};
        f32 metallic{0.0f};
        f32 roughness{0.5f};

        graphics::PipelineState pipeline_state{};
    };
} // namespace star::resources
