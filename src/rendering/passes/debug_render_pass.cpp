#include "star/rendering/passes/debug_render_pass.hpp"

#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/passes/auto_exposure_pass.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    DebugRenderPass::DebugRenderPass(DebugRenderer& debug_renderer, DebugRenderer& overlays,
                                     const PostProcessSettings& settings)
        : m_debug_renderer(debug_renderer), m_overlays(overlays), m_settings(settings) {}

    void DebugRenderPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;
        m_params = gpu.uniform("u_debugParams", UniformType::Vec4);
        m_exposure = gpu.uniform("s_exposure", UniformType::Sampler);
        m_post_params = gpu.uniform("u_postParams", UniformType::Vec4);
        m_view_projection = gpu.uniform("u_gridViewProj", UniformType::Mat4);
        m_inverse_view_projection = gpu.uniform("u_gridInvViewProj", UniformType::Mat4);
        m_eye = gpu.uniform("u_gridEye", UniformType::Vec4);
        m_style = gpu.uniform("u_gridStyle", UniformType::Vec4);
        m_color = gpu.uniform("u_gridColor", UniformType::Vec4);
    }

    void DebugRenderPass::set_exposure(const RenderContext& ctx, Viewport& viewport) const {
        const bool adapts = m_settings.enabled && m_settings.auto_exposure_enabled;
        const auto exposure = adapts ? AutoExposurePass::previous(viewport.resources()) : Handle<graphics::Texture>{};
        const Vector4 params{m_settings.enabled ? m_settings.exposure : 1.0f, exposure.is_valid() ? 1.0f : 0.0f, 0.0f,
                             0.0f};
        ctx.gpu.set_uniform(m_params, &params);
        const auto& resources = ctx.frame.resources;
        ctx.gpu.set_texture(m_exposure, 0,
                            exposure.is_valid() ? exposure : resources.get(resources.white_texture())->handle);
    }

    void DebugRenderPass::draw_grid(const RenderContext& ctx, Viewport& viewport, const DebugGrid& grid) const {
        const auto shader = ctx.frame.resources.program(resources::BuiltinShader::Grid);
        if (!shader.is_valid())
            return;

        auto& gpu = ctx.gpu;
        const u32 view = ctx.frame.views.acquire("Grid");
        viewport.bind_overlay(gpu, view);
        set_exposure(ctx, viewport);

        const auto view_projection = viewport.jittered_projection() * viewport.view_matrix();
        const auto inverse = view_projection.inversed();
        const auto& eye = viewport.camera_position();
        const Vector4 upright{};
        const Vector4 place{eye.x, eye.y, eye.z, 0.0f};
        const Vector4 style{grid.cell, grid.cells_per_major_line, grid.reach, 0.0f};
        gpu.set_uniform(m_post_params, &upright);
        gpu.set_uniform(m_view_projection, &view_projection);
        gpu.set_uniform(m_inverse_view_projection, &inverse);
        gpu.set_uniform(m_eye, &place);
        gpu.set_uniform(m_style, &style);
        gpu.set_uniform(m_color, &grid.color);
        draw_fullscreen(gpu, view, shader, graphics::BlendMode::AlphaBlend, graphics::DepthTest::LessEqual);
    }

    void DebugRenderPass::render(const RenderContext& ctx) {
        Viewport* viewport = ctx.frame.viewport;
        const auto* seen = ctx.frame.view;
        if (!seen || seen->is_capture || !viewport || !viewport->has_camera())
            return;
        if (!m_params.is_valid())
            resolve_uniforms(ctx.gpu);

        viewport->bind_overlay(ctx.gpu, ctx.view_id);
        const DebugRenderer::Target target{ctx.gpu, ctx.view_id, [&] { set_exposure(ctx, *viewport); }};
        m_overlays.draw(target);
        if (!seen->draw_debug)
            return;
        m_debug_renderer.draw(target);
        if (const auto& grid = m_debug_renderer.grid())
            draw_grid(ctx, *viewport, *grid);
    }

    void DebugRenderPass::post_render(const FrameContext& /*frame*/) {
        m_debug_renderer.clear();
        m_overlays.clear();
    }
} // namespace star::rendering
