#include "star/rendering/environment_atlas.hpp"

#include <algorithm>
#include <cmath>

#include "star/graphics/device.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::rendering {
    constexpr f32 IRRADIANCE_SOURCE_WIDTH = 16.0f;

    void EnvironmentAtlas::fit(const u32 width, const u32 probes) {
        if (m_target.is_valid() && m_target.width() == width && m_probes == probes)
            return;
        m_probes = probes;
        ++m_revision;
        m_target.create(m_device, width, width / 2 * strips(), {graphics::TextureFormat::RGBA16F},
                        {.name = "Environment", .wrap = graphics::TextureWrap::Panorama});
    }

    void EnvironmentAtlas::release() {
        if (!m_target.is_valid())
            return;
        m_target.destroy();
        ++m_revision;
    }

    void EnvironmentAtlas::draw_strip(const RenderContext& ctx, const Source& source, const u32 strip,
                                      const Vector4& bake, const bool is_soft) {
        using resources::BuiltinShader;
        auto& gpu = ctx.gpu;
        if (!m_post_params.is_valid()) {
            m_post_params = gpu.uniform("u_postParams", graphics::UniformType::Vec4);
            m_bake_params = gpu.uniform("u_iblBake", graphics::UniformType::Vec4);
            m_s_src = gpu.uniform("s_src", graphics::UniformType::Sampler);
        }

        const u32 height = m_target.width() / 2;
        const u32 view = ctx.frame.views.acquire(is_soft ? "Irradiance" : "Prefilter");
        const u32 place = m_device.caps().origin_bottom_left ? strips() - 1 - strip : strip;
        bind_target(gpu, view, m_target.framebuffer(), m_target.width(), height, place * height);
        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};
        gpu.set_uniform(m_post_params, &post);
        gpu.set_uniform(m_bake_params, &bake);
        gpu.set_texture(m_s_src, 0, source.map);
        draw_fullscreen(gpu, view,
                        m_resources.program(is_soft ? BuiltinShader::IblIrradiance : BuiltinShader::IblPrefilter));
    }

    void EnvironmentAtlas::draw_levels(const RenderContext& ctx, const Source& source, const u32 first_strip) {
        const auto texels = static_cast<f32>(source.width) * static_cast<f32>(source.height);
        const f32 texel_angle = 4.0f * math::Constantsf::pi / std::max(texels, 1.0f);
        for (u32 level = 0; level < LEVELS; ++level) {
            const f32 roughness = static_cast<f32>(level) / static_cast<f32>(LEVELS - 1);
            draw_strip(ctx, source, first_strip + level, {roughness, texel_angle, source.max_mip, 0.0f}, false);
        }
    }

    void EnvironmentAtlas::bake_sky(const RenderContext& ctx, const Source& source) {
        if (!m_target.is_valid())
            return;
        draw_levels(ctx, source, 0);
        const f32 soft_level =
            std::clamp(std::log2(static_cast<f32>(source.width) / IRRADIANCE_SOURCE_WIDTH), 0.0f, source.max_mip);
        draw_strip(ctx, source, LEVELS, {soft_level, 0.0f, 0.0f, 0.0f}, true);
    }

    void EnvironmentAtlas::bake_probe(const RenderContext& ctx, const Source& source, const u32 probe) {
        if (m_target.is_valid() && probe < m_probes)
            draw_levels(ctx, source, first_strip_of(probe));
    }
} // namespace star::rendering
