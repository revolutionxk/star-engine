#include "star/rendering/passes/post_pass.hpp"

#include "star/graphics/device.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/shader.hpp"

namespace star::rendering {
    std::vector<const ImageEffect*> effects_of(const resources::ShaderKind kind, const PostProcessSettings& settings,
                                               const resources::ResourceManager& resources) {
        std::vector<const ImageEffect*> effects;
        if (!settings.enabled)
            return effects;
        for (const auto& effect : settings.effects) {
            const auto* shader = resources.get(effect.shader);
            if (effect.enabled && shader && shader->kind == kind &&
                shader->program(resources::ShaderPass::Effect).is_valid())
                effects.push_back(&effect);
        }
        return effects;
    }

    PostPass::PostPass(graphics::Device& device, resources::ResourceManager& resources,
                       const PostProcessSettings& settings, const resources::BuiltinShader shader)
        : m_device(device), m_resources(resources), m_settings(settings), m_program(shader) {}

    bool PostPass::ensure_ready(graphics::DeviceContext& gpu) {
        m_shader = m_resources.program(m_program);
        if (!m_shader.is_valid())
            return false;

        if (!m_uniforms_resolved) {
            m_post_params = gpu.uniform("u_postParams", graphics::UniformType::Vec4);
            resolve_uniforms(gpu);
            m_uniforms_resolved = true;
        }
        return true;
    }
} // namespace star::rendering
