#include "star/rendering/passes/effect_pass.hpp"

#include <vector>

#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/shader_inputs.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using resources::ShaderKind;

    EffectPass::EffectPass(graphics::Device& device, resources::ResourceManager& resources,
                           const PostProcessSettings& settings, RenderSystem& render_system, const ShaderKind kind)
        : PostPass(device, resources, settings, resources::BuiltinShader::Copy), m_render_system(render_system),
          m_kind(kind) {}

    void EffectPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        m_s_color = gpu.uniform("s_color", graphics::UniformType::Sampler);
        m_s_depth = gpu.uniform("s_sceneDepth", graphics::UniformType::Sampler);
        m_s_normal = gpu.uniform("s_sceneNormal", graphics::UniformType::Sampler);
    }

    const RenderTarget* EffectPass::next_target(Viewport& viewport, const bool is_last, const bool is_odd) const {
        const bool is_effect = m_kind == ShaderKind::Effect;
        if (is_last && !is_effect)
            return nullptr;
        return viewport.resources().target(
            is_effect ? (is_odd ? "effect_b" : "effect_a") : (is_odd ? "grade_b" : "grade_a"), viewport.width(),
            viewport.height(), is_effect ? graphics::TextureFormat::RGBA16F : graphics::TextureFormat::RGBA8);
    }

    void EffectPass::render(const RenderContext& ctx) {
        using graphics::Sampling;
        auto* viewport = ctx.frame.viewport;
        if (!viewport || !viewport->has_camera() || !ensure_ready(ctx.gpu))
            return;
        const auto effects = effects_of(m_kind, m_settings, m_resources);

        auto& images = viewport->resources();
        const auto source = m_kind == ShaderKind::Effect ? resource_names::LIT : resource_names::LDR;
        for (std::size_t i = 0; i < effects.size(); ++i) {
            const bool is_last = i + 1 == effects.size();
            const auto* target = next_target(*viewport, is_last, i % 2 == 1);
            const u32 view = ctx.frame.views.acquire(name());
            bind_target(ctx.gpu, view, target ? target->framebuffer() : viewport->display_framebuffer(),
                        viewport->width(), viewport->height());
            m_render_system.describe_output(ctx.gpu, view, *viewport);
            ctx.gpu.set_texture(m_s_color, 0, images.texture(source));
            ctx.gpu.set_texture(m_s_depth, 1, images.texture(resource_names::DEPTH), Sampling::Point);
            ctx.gpu.set_texture(m_s_normal, 2, images.texture(resource_names::NORMAL), Sampling::Point);
            bind_inputs(ctx.gpu, effects[i]->shader, effects[i]->inputs, m_resources);
            draw_fullscreen(ctx.gpu, view, m_resources.get(effects[i]->shader)->program(resources::ShaderPass::Effect));
            if (target)
                images.publish(source, target->color_texture());
        }
    }
} // namespace star::rendering
