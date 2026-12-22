#include "star/rendering/shader_inputs.hpp"

#include "star/graphics/device_context.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    void bind_inputs(graphics::DeviceContext& gpu, const Handle<resources::Shader> handle,
                     const resources::ShaderInputs& inputs, const resources::ResourceManager& resources) {
        const auto* shader = resources.get(handle);
        if (!shader)
            return;
        const auto white = resources.get(resources.white_texture())->handle;
        for (const auto& parameter : shader->parameters) {
            if (!parameter.is_texture()) {
                const auto value = inputs.value_of(parameter);
                gpu.set_uniform(gpu.uniform(parameter.name, graphics::UniformType::Vec4), &value);
                continue;
            }
            const auto* texture = resources.get(inputs.image_of(parameter));
            gpu.set_texture(gpu.uniform(parameter.name, graphics::UniformType::Sampler), parameter.stage,
                            texture && texture->handle.is_valid() ? texture->handle : white);
        }
    }
} // namespace star::rendering
