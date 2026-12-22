#include "star/rendering/passes/ssao_pass.hpp"

#include <algorithm>

#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using resources::BuiltinShader;

    constexpr f32 FURTHEST_PER_FADE = 2.0f;

    HalfDepthPass::HalfDepthPass(graphics::Device& device, resources::ResourceManager& resources,
                                 const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, BuiltinShader::HalfDepth), m_render_system(render_system) {}

    void HalfDepthPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        m_s_depth = gpu.uniform("s_depth", graphics::UniformType::Sampler);
    }

    void HalfDepthPass::render(const RenderContext& ctx) {
        Viewport* viewport = ctx.frame.viewport;
        if (!m_settings.enabled || (!m_settings.ssao_enabled && !m_settings.ssr_enabled) || !viewport ||
            !viewport->has_camera() || !ensure_ready(ctx.gpu))
            return;
        auto& images = viewport->resources();
        const auto* target = images.target("half_depth", (viewport->width() + 1) / 2, (viewport->height() + 1) / 2,
                                           graphics::TextureFormat::R32F);
        if (!target)
            return;
        bind_target(ctx.gpu, ctx.view_id, *target, graphics::ClearFlags::None);
        m_render_system.describe_view(ctx.gpu, ctx.view_id, *viewport);
        ctx.gpu.set_texture(m_s_depth, 0, images.texture(resource_names::DEPTH), graphics::Sampling::Point);
        draw_fullscreen(ctx.gpu, ctx.view_id, m_shader);
        images.publish(resource_names::HALF_DEPTH, target->color_texture());
    }

    SsaoPass::SsaoPass(graphics::Device& device, resources::ResourceManager& resources,
                       const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, BuiltinShader::Ao), m_render_system(render_system) {}

    void SsaoPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;
        m_params = gpu.uniform("u_ao", UniformType::Vec4);
        m_size = gpu.uniform("u_aoSize", UniformType::Vec4);
        m_s_depth = gpu.uniform("s_depth", UniformType::Sampler);
        m_s_geometry = gpu.uniform("s_geometry", UniformType::Sampler);
        m_s_ao = gpu.uniform("s_ao", UniformType::Sampler);
        m_s_full_depth = gpu.uniform("s_fullDepth", UniformType::Sampler);
    }

    void SsaoPass::render(const RenderContext& ctx) {
        using graphics::Sampling;
        using graphics::TextureFormat;
        Viewport* viewport = ctx.frame.viewport;
        if (!m_settings.enabled || !m_settings.ssao_enabled || !viewport || !viewport->has_camera() ||
            !ensure_ready(ctx.gpu))
            return;

        auto& images = viewport->resources();
        const u32 width = (viewport->width() + 1) / 2;
        const u32 height = (viewport->height() + 1) / 2;
        const auto half_depth = images.texture(resource_names::HALF_DEPTH);
        const auto* raw = images.target("ao_raw", width, height, TextureFormat::R8);
        const auto* blurred = images.target("ao_blurred", width, height, TextureFormat::R8);
        const auto* full = images.target("ao", viewport->width(), viewport->height(), TextureFormat::R8);
        if (!half_depth.is_valid() || !raw || !blurred || !full)
            return;

        auto& gpu = ctx.gpu;
        const auto depth = images.texture(resource_names::DEPTH);
        const Vector4 size{static_cast<f32>(width), static_cast<f32>(height), 0.0f, 0.0f};
        const Vector4 params{m_settings.ssao_radius, m_settings.ssao_power, m_settings.ssao_fade * FURTHEST_PER_FADE,
                             std::min(m_settings.ssao_strength, 1.0f)};

        const auto draw = [&](const std::string_view label, const RenderTarget& target, const BuiltinShader shader) {
            const u32 view = ctx.frame.views.acquire(label);
            bind_target(gpu, view, target, graphics::ClearFlags::None);
            m_render_system.describe_view(gpu, view, *viewport);
            gpu.set_uniform(m_params, &params);
            gpu.set_uniform(m_size, &size);
            draw_fullscreen(gpu, view, m_resources.program(shader));
        };

        gpu.set_texture(m_s_depth, 0, half_depth, Sampling::Point);
        gpu.set_texture(m_s_geometry, 1, images.texture(resource_names::NORMAL), Sampling::Point);
        draw("Ao", *raw, BuiltinShader::Ao);

        gpu.set_texture(m_s_depth, 0, half_depth, Sampling::Point);
        gpu.set_texture(m_s_ao, 1, raw->color_texture(), Sampling::Point);
        draw("AoBlur", *blurred, BuiltinShader::AoBlur);

        gpu.set_texture(m_s_depth, 0, half_depth, Sampling::Point);
        gpu.set_texture(m_s_ao, 1, blurred->color_texture(), Sampling::Point);
        gpu.set_texture(m_s_full_depth, 2, depth, Sampling::Point);
        draw("AoUpsample", *full, BuiltinShader::AoUpsample);

        images.publish(resource_names::AO, full->color_texture());
    }
} // namespace star::rendering
