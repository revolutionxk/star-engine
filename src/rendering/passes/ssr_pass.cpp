#include "star/rendering/passes/ssr_pass.hpp"

#include <array>

#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr std::array STEPS{0.0f, 20.0f, 36.0f, 56.0f, 96.0f};

    SsrPass::SsrPass(graphics::Device& device, resources::ResourceManager& resources,
                     const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, resources::BuiltinShader::Reflections), m_render_system(render_system) {
    }

    void SsrPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;
        m_params = gpu.uniform("u_reflections", UniformType::Vec4);
        m_s_depth = gpu.uniform("s_depth", UniformType::Sampler);
        m_s_geometry = gpu.uniform("s_geometry", UniformType::Sampler);
        m_s_velocity = gpu.uniform("s_velocity", UniformType::Sampler);
        m_s_history = gpu.uniform("s_history", UniformType::Sampler);
        m_s_traced = gpu.uniform("s_traced", UniformType::Sampler);
        m_s_half_depth = gpu.uniform("s_halfDepth", UniformType::Sampler);
    }

    void SsrPass::render(const RenderContext& ctx) {
        using graphics::Sampling;
        using graphics::TextureFormat;
        Viewport* viewport = ctx.frame.viewport;
        if (!m_settings.enabled || !m_settings.ssr_enabled || !viewport || !viewport->has_history() ||
            !ensure_ready(ctx.gpu))
            return;

        auto& images = viewport->resources();
        const auto* traced = images.target("reflections_traced", viewport->render_width(), viewport->render_height(),
                                           TextureFormat::RGBA16F);
        const auto* blurred =
            images.target("reflections", viewport->render_width(), viewport->render_height(), TextureFormat::RGBA16F);
        if (!traced || !blurred)
            return;

        auto& gpu = ctx.gpu;
        const auto depth = images.texture(resource_names::DEPTH);
        const auto geometry = images.texture(resource_names::NORMAL);
        const Vector4 params{m_settings.ssr_max_distance, m_settings.ssr_thickness, m_settings.ssr_intensity,
                             STEPS[static_cast<std::size_t>(ctx.frame.quality.reflections)]};

        bind_target(gpu, ctx.view_id, *traced, graphics::ClearFlags::None);
        m_render_system.describe_view(gpu, ctx.view_id, *viewport);
        gpu.set_uniform(m_params, &params);
        gpu.set_texture(m_s_depth, 0, depth, Sampling::Point);
        gpu.set_texture(m_s_geometry, 1, geometry, Sampling::Point);
        gpu.set_texture(m_s_velocity, 2, images.texture(resource_names::VELOCITY), Sampling::Point);
        gpu.set_texture(m_s_history, 3, viewport->hdr_color_texture());
        gpu.set_texture(m_s_half_depth, 4, images.texture(resource_names::HALF_DEPTH), Sampling::Point);
        m_render_system.bind_decals(gpu, *viewport);
        draw_fullscreen(gpu, ctx.view_id, m_shader);

        const u32 view = ctx.frame.views.acquire("ReflectBlur");
        bind_target(gpu, view, *blurred, graphics::ClearFlags::None);
        m_render_system.describe_view(gpu, view, *viewport);
        gpu.set_texture(m_s_depth, 0, depth, Sampling::Point);
        gpu.set_texture(m_s_geometry, 1, geometry, Sampling::Point);
        gpu.set_texture(m_s_traced, 2, traced->color_texture());
        m_render_system.bind_decals(gpu, *viewport);
        draw_fullscreen(gpu, view, m_resources.program(resources::BuiltinShader::ReflectionsBlur));

        images.publish(resource_names::REFLECTIONS, blurred->color_texture());
    }
} // namespace star::rendering
