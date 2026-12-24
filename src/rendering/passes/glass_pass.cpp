#include "star/rendering/passes/glass_pass.hpp"

#include <algorithm>

#include "star/graphics/device.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    GlassPass::GlassPass(graphics::Device& device, resources::ResourceManager& resources,
                         const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, resources::BuiltinShader::Behind), m_render_system(render_system) {}

    void GlassPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        m_source = gpu.uniform("s_src", graphics::UniformType::Sampler);
        m_depth = gpu.uniform("s_depth", graphics::UniformType::Sampler);
    }

    void GlassPass::render(const RenderContext& ctx) {
        auto* viewport = ctx.frame.viewport;
        const bool is_worth_it = ctx.frame.quality.reflections != Detail::Off || m_render_system.has_water();
        if (!viewport || !m_render_system.has_glass() || !is_worth_it || !ensure_ready(ctx.gpu))
            return;
        auto& images = viewport->resources();
        const u32 shrink = ctx.frame.quality.reflections >= Detail::High ? 1 : 2;
        const u32 width = std::max(viewport->render_width() / shrink, 1u);
        const u32 height = std::max(viewport->render_height() / shrink, 1u);
        const auto* behind = images.target("behind", width, height, graphics::TextureFormat::RGBA16F);
        if (!behind)
            return;
        bind_target(ctx.gpu, ctx.view_id, *behind);
        m_render_system.describe_view(ctx.gpu, ctx.view_id, *viewport);
        ctx.gpu.set_texture(m_source, 0, viewport->hdr_color_texture());
        ctx.gpu.set_texture(m_depth, 1, images.texture(resource_names::DEPTH), graphics::Sampling::Point);
        draw_fullscreen(ctx.gpu, ctx.view_id, m_shader);
        images.publish(resource_names::BEHIND, behind->color_texture());
    }
} // namespace star::rendering
