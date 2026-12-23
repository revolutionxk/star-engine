#pragma once

#include <span>
#include <vector>

#include <bgfx/embedded_shader.h>

#include "star/core/handle.hpp"
#include "star/graphics/shader.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    struct EmbeddedShaderPair {
        const bgfx::EmbeddedShader* vertex;
        const bgfx::EmbeddedShader* fragment;
    };

    [[nodiscard]] EmbeddedShaderPair embedded_pair_for(BuiltinShader id) noexcept;

    [[nodiscard]] std::vector<std::span<const u8>> embedded_code(BuiltinShader id);
    [[nodiscard]] Handle<graphics::Shader> create_embedded_program(graphics::Device& device, BuiltinShader id);
} // namespace star::resources
