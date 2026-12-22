#include "star/rendering/passes/taa_pass.hpp"

#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    TaaPass::TaaPass(graphics::Device& device, resources::ResourceManager& resources,
                     const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, resources::BuiltinShader::Taa), m_render_system(render_system) {}

    void TaaPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;

        m_params = gpu.uniform("u_taa", UniformType::Vec4);
        m_shift = gpu.uniform("u_taaShift", UniformType::Vec4);
        m_s_current = gpu.uniform("s_current", UniformType::Sampler);
        m_s_history = gpu.uniform("s_history", UniformType::Sampler);
        m_s_depth = gpu.uniform("s_depth", UniformType::Sampler);
        m_s_velocity = gpu.uniform("s_velocity", UniformType::Sampler);
    }

    void TaaPass::render(const RenderContext& ctx) {
        Viewport* viewport = ctx.frame.viewport;
        if (!m_settings.enabled || !m_settings.taa_enabled || !viewport)
            return;

        auto& gpu = ctx.gpu;
        if (!ensure_ready(gpu))
            return;

        auto& res = viewport->resources();
        const auto lit = res.texture(resource_names::LIT);
        const auto depth = res.texture(resource_names::DEPTH);
        const auto velocity = res.texture(resource_names::VELOCITY);
        if (!lit.is_valid() || !depth.is_valid())
            return;

        const u32 w = viewport->width();
        const u32 h = viewport->height();
        RenderTarget* a = res.target("taa_a", w, h, graphics::TextureFormat::RGBA16F);
        RenderTarget* b = res.target("taa_b", w, h, graphics::TextureFormat::RGBA16F);
        if (!a || !b)
            return;

        u64& frames = res.counter("taa_frames");
        const bool even = frames % 2 == 0;
        const RenderTarget* out = even ? a : b;
        const RenderTarget* history = even ? b : a;

        bind_target(gpu, ctx.view_id, *out, graphics::ClearFlags::None);
        m_render_system.describe_output(gpu, ctx.view_id, *viewport);
        const bool has_history = frames > 0 && viewport->has_history();
        const Vector4 params{m_settings.taa_blend, has_history ? 1.0f : 0.0f,
                             static_cast<f32>(viewport->render_width()), static_cast<f32>(viewport->render_height())};
        const Vector4 shift{viewport->jitter().x, viewport->jitter().y, viewport->render_scale(), 0.0f};
        gpu.set_uniform(m_params, &params);
        gpu.set_uniform(m_shift, &shift);
        gpu.set_texture(m_s_current, 0, lit, graphics::Sampling::Point);
        gpu.set_texture(m_s_history, 1, history->color_texture(0));
        gpu.set_texture(m_s_depth, 2, depth, graphics::Sampling::Point);
        gpu.set_texture(m_s_velocity, 3, velocity, graphics::Sampling::Point);
        draw_fullscreen(gpu, ctx.view_id, m_shader);

        res.publish(resource_names::LIT, out->color_texture(0));
        ++frames;
    }
} // namespace star::rendering
