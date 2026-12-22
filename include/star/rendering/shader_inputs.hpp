#pragma once

#include "star/core/handle.hpp"

namespace star::graphics {
    class DeviceContext;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
    struct Shader;
    struct ShaderInputs;
} // namespace star::resources

namespace star::rendering {
    void bind_inputs(graphics::DeviceContext& gpu, Handle<resources::Shader> shader,
                     const resources::ShaderInputs& inputs, const resources::ResourceManager& resources);
} // namespace star::rendering
