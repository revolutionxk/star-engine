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

    void IblPass::bake_dfg(const RenderContext& ctx) {
        if (!m_dfg.is_valid() && !m_dfg.create(m_device, DFG_SIZE, DFG_SIZE, {graphics::TextureFormat::RG16F}))
            return;

        const u32 view = ctx.frame.views.acquire("Dfg");
        bind_target(ctx.gpu, view, m_dfg);
        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};
        ctx.gpu.set_uniform(m_post_params, &post);
        draw_fullscreen(ctx.gpu, view, m_resources.program(resources::BuiltinShader::IblBrdf));
        m_dfg_ready = true;
    }

    bool IblPass::bake_environment(const RenderContext& ctx, const RenderSystem::EnvironmentState& source) {
        using resources::BuiltinShader;
        const u32 width = std::min(source.width, LARGEST_WIDTH);
        const u32 strip = width / 2;
        const u32 height = strip * (LEVELS + 1);
        if ((m_environment.width() != width || m_environment.height() != height) &&
            !m_environment.create(m_device, width, height, {graphics::TextureFormat::RGBA16F},
                                  {.wrap = graphics::TextureWrap::Panorama}))
            return false;

        const f32 source_width = static_cast<f32>(std::max(source.width, 1u));
        const f32 source_height = static_cast<f32>(std::max(source.height, 1u));
        const f32 texel_angle = 4.0f * math::Constantsf::pi / (source_width * source_height);
        const f32 blurred_lod = std::clamp(std::log2(source_width / 16.0f), 0.0f, source.max_mip);

        for (u32 i = 0; i <= LEVELS; ++i) {
            const bool is_irradiance = i == LEVELS;
            const u32 view = ctx.frame.views.acquire(is_irradiance ? "Irradiance" : "Prefilter");
            const u32 place = m_device.caps().origin_bottom_left ? LEVELS - i : i;
            bind_target(ctx.gpu, view, m_environment.framebuffer(), width, strip, place * strip);

            const f32 roughness = static_cast<f32>(i) / static_cast<f32>(LEVELS - 1);
            const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};
            const Vector4 bake = is_irradiance ? Vector4{blurred_lod, 0.0f, 0.0f, 0.0f}
                                               : Vector4{roughness, texel_angle, source.max_mip, 0.0f};
            ctx.gpu.set_uniform(m_post_params, &post);
            ctx.gpu.set_uniform(m_bake_params, &bake);
            ctx.gpu.set_texture(m_s_src, 0, source.map);
            draw_fullscreen(
                ctx.gpu, view,
                m_resources.program(is_irradiance ? BuiltinShader::IblIrradiance : BuiltinShader::IblPrefilter));
        }
        return true;
    }

    void IblPass::render(const RenderContext& ctx) {
        const auto& env = m_render_system.environment();
        if (env.map == m_baked_source && env.revision == m_baked_revision && m_dfg_ready)
            return;

        resolve_uniforms(ctx.gpu);
        if (!m_dfg_ready)
            bake_dfg(ctx);

        RenderSystem::IblState state{.dfg = m_dfg.color_texture(0)};
        if (env.map.is_valid()) {
            if (!bake_environment(ctx, env))
                return;
            state.environment = m_environment.color_texture(0);
            state.levels = LEVELS;
            state.width = m_environment.width();
            state.strip_pad = 1.0f / static_cast<f32>(m_environment.width());
        } else {
            m_environment.destroy();
        }
        m_render_system.set_ibl(state);
        m_baked_source = env.map;
        m_baked_revision = env.revision;
    }
} // namespace star::rendering
