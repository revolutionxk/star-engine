#include "star/rendering/passes/ibl_pass.hpp"

#include <algorithm>
#include <cmath>

#include "star/core/common.hpp"
#include "star/graphics/device.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/shader.hpp"

namespace star::rendering {
    IblPass::IblPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system)
        : m_device(device), m_resources(resources), m_render_system(render_system) {}

    IblPass::~IblPass() = default;

    void IblPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        if (m_post_params.is_valid())
            return;
        m_post_params = gpu.uniform("u_postParams", graphics::UniformType::Vec4);
        m_bake_params = gpu.uniform("u_iblBake", graphics::UniformType::Vec4);
        m_s_src = gpu.uniform("s_src", graphics::UniformType::Sampler);
    }

    void IblPass::bake_brdf(const RenderContext& ctx) {
        if (!m_brdf.is_valid() &&
            !m_brdf.create(m_device, BRDF_SIZE, BRDF_SIZE, {graphics::TextureFormat::RGBA16F}, false))
            return;

        auto& gpu = ctx.gpu;
        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};

        const u32 view = ctx.frame.views.acquire("IblBrdf");
        bind_target(gpu, view, m_brdf);
        gpu.set_uniform(m_post_params, &post);
        draw_fullscreen(gpu, view, m_resources.program(resources::BuiltinShader::IblBrdf));

        m_brdf_ready = true;
    }

    bool IblPass::bake_environment(const RenderContext& ctx, const RenderSystem::EnvironmentState& source) {
        const u32 specular_width = std::min(source.width, SPECULAR_WIDTH);
        const u32 strip_height = specular_width / 2;
        const u32 irradiance_width = std::min(source.width / 4, IRRADIANCE_WIDTH);
        const auto fit = [this](RenderTarget& target, const u32 width, const u32 height) {
            if (target.is_valid() && target.width() == width && target.height() == height)
                return true;
            return target.create(m_device, width, height, {graphics::TextureFormat::RGBA16F}, false,
                                 graphics::TextureWrap::Panorama);
        };
        if (!fit(m_irradiance, irradiance_width, irradiance_width / 2) ||
            !fit(m_specular, specular_width, strip_height * SPECULAR_LEVELS))
            return false;

        auto& gpu = ctx.gpu;
        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};

        const f32 width = static_cast<f32>(std::max(source.width, 1u));
        const f32 height = static_cast<f32>(std::max(source.height, 1u));
        const f32 max_lod = source.max_mip;
        const f32 sa_texel = 4.0f * 3.14159265359f / (width * height);
        const f32 irradiance_lod = std::clamp(std::log2(width / 16.0f), 0.0f, max_lod);

        {
            const u32 view = ctx.frame.views.acquire("IblIrradiance");
            bind_target(gpu, view, m_irradiance);

            const Vector4 bake{irradiance_lod, 0.0f, 0.0f, 0.0f};
            gpu.set_uniform(m_post_params, &post);
            gpu.set_uniform(m_bake_params, &bake);
            gpu.set_texture(m_s_src, 0, source.map);
            draw_fullscreen(gpu, view, m_resources.program(resources::BuiltinShader::IblIrradiance));
        }

        for (u32 level = 0; level < SPECULAR_LEVELS; ++level) {
            const u32 view = ctx.frame.views.acquire("IblPrefilter");
            bind_target(gpu, view, m_specular.framebuffer(), specular_width, strip_height, level * strip_height);

            const f32 roughness = static_cast<f32>(level) / static_cast<f32>(SPECULAR_LEVELS - 1);
            const Vector4 bake{roughness, sa_texel, max_lod, 0.0f};
            gpu.set_uniform(m_post_params, &post);
            gpu.set_uniform(m_bake_params, &bake);
            gpu.set_texture(m_s_src, 0, source.map);
            draw_fullscreen(gpu, view, m_resources.program(resources::BuiltinShader::IblPrefilter));
        }

        return true;
    }

    void IblPass::release_environment() {
        m_irradiance.destroy();
        m_specular.destroy();
        m_baked_source = {};
        m_render_system.set_ibl({});
    }

    void IblPass::render(const RenderContext& ctx) {
        const auto& env = m_render_system.environment();
        if (env.map == m_baked_source && env.revision == m_baked_revision)
            return;

        if (!env.map.is_valid()) {
            release_environment();
            return;
        }

        resolve_uniforms(ctx.gpu);

        if (!m_brdf_ready)
            bake_brdf(ctx);

        if (!bake_environment(ctx, env))
            return;

        RenderSystem::IblState state;
        state.irradiance = m_irradiance.color_texture(0);
        state.specular = m_specular.color_texture(0);
        state.brdf_lut = m_brdf.color_texture(0);
        state.specular_levels = static_cast<f32>(SPECULAR_LEVELS);
        state.specular_strip_pad = 0.5f * static_cast<f32>(SPECULAR_LEVELS) / static_cast<f32>(m_specular.height());
        m_render_system.set_ibl(state);

        m_baked_source = env.map;
        m_baked_revision = env.revision;
    }
} // namespace star::rendering
