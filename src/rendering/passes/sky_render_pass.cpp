#include "star/rendering/passes/sky_render_pass.hpp"

#include "star/rendering/fullscreen.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::rendering {
    SkyRenderPass::SkyRenderPass(RenderSystem& render_system, resources::ResourceManager& resources)
        : m_render_system(render_system), m_resources(resources) {}

    void SkyRenderPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        if (m_skybox_params.is_valid())
            return;
        m_uniforms.resolve(gpu);
        m_skybox_params = gpu.uniform("u_skyboxParams", graphics::UniformType::Vec4);
        m_s_env_map = gpu.uniform("s_envMap", graphics::UniformType::Sampler);
        m_s_transmittance = gpu.uniform("s_transmittance", graphics::UniformType::Sampler);
        m_s_sky_view = gpu.uniform("s_skyView", graphics::UniformType::Sampler);
    }

    void SkyRenderPass::render(const RenderContext& ctx) {
        if (!ctx.frame.viewport || !ctx.frame.scene || !shows_light(ctx.frame.viewport->mode()))
            return;

        resolve_uniforms(ctx.gpu);
        const bool is_capture = ctx.frame.view && ctx.frame.view->is_capture;
        if (ctx.frame.scene->atmosphere && !is_capture)
            draw_atmosphere(ctx, *ctx.frame.viewport);
        else if (m_render_system.environment().map.is_valid())
            draw_environment(ctx, *ctx.frame.viewport);
    }

    void SkyRenderPass::draw_atmosphere(const RenderContext& ctx, Viewport& viewport) const {
        const auto sky_view = viewport.resources().texture(resource_names::SKY_VIEW);
        if (!sky_view.is_valid())
            return;

        viewport.bind_overlay(ctx.gpu, ctx.view_id);
        m_uniforms.upload(ctx.gpu, *ctx.frame.scene->atmosphere, sky_view_height(viewport));
        ctx.gpu.set_texture(m_s_transmittance, 0, viewport.resources().texture(resource_names::SKY_TRANSMITTANCE));
        ctx.gpu.set_texture(m_s_sky_view, 1, sky_view);
        draw_fullscreen(ctx.gpu, ctx.view_id, m_resources.program(resources::BuiltinShader::Sky),
                        graphics::BlendMode::Opaque, graphics::DepthTest::LessEqual);
    }

    void SkyRenderPass::draw_environment(const RenderContext& ctx, const Viewport& viewport) const {
        const auto& env = m_render_system.environment();
        viewport.bind_overlay(ctx.gpu, ctx.view_id);
        const Vector4 params{env.intensity, 0.0f, 0.0f, 0.0f};
        ctx.gpu.set_uniform(m_skybox_params, &params);
        ctx.gpu.set_texture(m_s_env_map, 0, env.map);
        draw_fullscreen(ctx.gpu, ctx.view_id, m_resources.program(resources::BuiltinShader::Skybox),
                        graphics::BlendMode::Opaque, graphics::DepthTest::LessEqual);
    }
} // namespace star::rendering
