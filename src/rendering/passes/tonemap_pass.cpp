#include "star/rendering/passes/tonemap_pass.hpp"

#include <algorithm>
#include <array>

#include "star/graphics/device.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr f32 SHARPNESS = 0.18f;

    TonemapPass::TonemapPass(graphics::Device& device, resources::ResourceManager& resources,
                             const PostProcessSettings& settings)
        : PostPass(device, resources, settings, resources::BuiltinShader::Tonemap) {}

    void TonemapPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;

        m_tonemap_params = gpu.uniform("u_tonemapParams", UniformType::Vec4);
        m_s_hdr = gpu.uniform("s_hdr", UniformType::Sampler);
        m_s_bloom = gpu.uniform("s_bloom", UniformType::Sampler);
        m_s_exposure = gpu.uniform("s_exposure", UniformType::Sampler);
        m_s_table = gpu.uniform("s_table", UniformType::Sampler);
        m_s_zone_table = gpu.uniform("s_zoneTable", UniformType::Sampler);
        m_color_params = gpu.uniform("u_colorParams", UniformType::Vec4, 2);
        m_table_params = gpu.uniform("u_tableParams", UniformType::Vec4);
    }

    void TonemapPass::render(const RenderContext& ctx) {
        Viewport* viewport = ctx.frame.viewport;
        if (!viewport)
            return;

        auto& gpu = ctx.gpu;
        if (!ensure_ready(gpu))
            return;

        auto& res = viewport->resources();
        const auto lit = res.texture(resource_names::LIT);
        if (!lit.is_valid())
            return;

        const auto bloom = res.texture(resource_names::BLOOM);

        const u32 w = viewport->width();
        const u32 h = viewport->height();

        const bool has_grades = !effects_of(resources::ShaderKind::Grade, m_settings, m_resources).empty();
        const RenderTarget* ldr = m_settings.resolve_needs_fxaa() || has_grades
                                      ? res.target("ldr", w, h, graphics::TextureFormat::RGBA8)
                                      : nullptr;

        if (ldr) {
            bind_target(gpu, ctx.view_id, *ldr);
        } else {
            bind_target(gpu, ctx.view_id, viewport->display_framebuffer(), w, h);
        }

        const f32 bloom_intensity = bloom.is_valid() ? m_settings.bloom_intensity : 0.0f;
        const f32 sharpness = m_settings.enabled && m_settings.taa_enabled ? SHARPNESS : 0.0f;
        const f32 manual_exposure = m_settings.enabled ? m_settings.exposure : 1.0f;
        const Vector4 params{flip_v(m_device), manual_exposure, bloom_intensity, sharpness};
        gpu.set_uniform(m_post_params, &params);

        const auto exposure = res.texture(resource_names::EXPOSURE);
        const bool auto_exposure = m_settings.auto_exposure_enabled && exposure.is_valid();

        const Tonemap tonemap = m_settings.enabled ? m_settings.tonemap : Tonemap::None;
        const Vector4 tonemap_params{static_cast<f32>(tonemap), auto_exposure ? 1.0f : 0.0f, 1.0f / static_cast<f32>(w),
                                     1.0f / static_cast<f32>(h)};
        gpu.set_uniform(m_tonemap_params, &tonemap_params);

        const bool is_graded = m_settings.enabled;
        const f32 warmth = is_graded ? std::clamp(m_settings.temperature, -1.0f, 1.0f) : 0.0f;
        const f32 tint = is_graded ? std::clamp(m_settings.tint, -1.0f, 1.0f) : 0.0f;
        const Vector3 balance{1.0f + 0.35f * warmth + 0.1f * tint, 1.0f + 0.03f * warmth - 0.2f * tint,
                              1.0f - 0.45f * warmth + 0.1f * tint};
        const f32 brightness = balance.dot({0.2126f, 0.7152f, 0.0722f});
        const std::array color_params{Vector4{balance.x / brightness, balance.y / brightness, balance.z / brightness,
                                              is_graded ? m_settings.vignette : 0.0f},
                                      Vector4{is_graded ? std::max(m_settings.contrast, 0.0f) : 1.0f,
                                              is_graded ? std::max(m_settings.saturation, 0.0f) : 1.0f,
                                              static_cast<f32>(w) / static_cast<f32>(h), 0.0f}};
        gpu.set_uniform(m_color_params, color_params.data(), 2);

        const auto* table = is_graded ? m_resources.get(m_settings.color_table) : nullptr;
        const auto* zone_table = is_graded ? m_resources.get(m_settings.zone_table) : nullptr;
        const auto strength = [](const resources::Texture* image, const f32 wanted) {
            return image && image->handle.is_valid() ? std::clamp(wanted, 0.0f, 1.0f) : 0.0f;
        };
        const auto steps = [](const resources::Texture* image) {
            return image ? static_cast<f32>(image->height) : 2.0f;
        };
        const Vector4 table_params{strength(table, m_settings.color_table_strength), steps(table),
                                   strength(zone_table, m_settings.zone_table_strength), steps(zone_table)};
        gpu.set_uniform(m_table_params, &table_params);
        gpu.set_texture(m_s_table, 3, table_params.x > 0.0f ? table->handle : lit);
        gpu.set_texture(m_s_zone_table, 4, table_params.z > 0.0f ? zone_table->handle : lit);

        gpu.set_texture(m_s_hdr, 0, lit);
        gpu.set_texture(m_s_bloom, 1, bloom.is_valid() ? bloom : lit);
        gpu.set_texture(m_s_exposure, 2, auto_exposure ? exposure : lit);
        draw_fullscreen(gpu, ctx.view_id, m_shader);

        if (ldr) {
            res.publish(resource_names::LDR, ldr->color_texture(0));
        }
    }

    FxaaPass::FxaaPass(graphics::Device& device, resources::ResourceManager& resources,
                       const PostProcessSettings& settings)
        : PostPass(device, resources, settings, resources::BuiltinShader::Fxaa) {}

    void FxaaPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        m_fxaa_params = gpu.uniform("u_fxaaParams", graphics::UniformType::Vec4);
        m_s_src = gpu.uniform("s_src", graphics::UniformType::Sampler);
    }

    void FxaaPass::render(const RenderContext& ctx) {
        Viewport* viewport = ctx.frame.viewport;
        if (!m_settings.resolve_needs_fxaa() || !viewport)
            return;

        auto& gpu = ctx.gpu;
        if (!ensure_ready(gpu))
            return;

        auto& res = viewport->resources();
        const auto ldr = res.texture(resource_names::LDR);
        if (!ldr.is_valid())
            return;

        const u32 w = viewport->width();
        const u32 h = viewport->height();

        const bool has_grades = !effects_of(resources::ShaderKind::Grade, m_settings, m_resources).empty();
        const RenderTarget* smoothed =
            has_grades ? res.target("ldr_smooth", w, h, graphics::TextureFormat::RGBA8) : nullptr;
        bind_target(gpu, ctx.view_id, smoothed ? smoothed->framebuffer() : viewport->display_framebuffer(), w, h);
        if (smoothed)
            res.publish(resource_names::LDR, smoothed->color_texture());

        const Vector4 flip_params{flip_v(m_device), 0.0f, 0.0f, 0.0f};
        gpu.set_uniform(m_post_params, &flip_params);
        const Vector4 fxaa_params{1.0f / static_cast<f32>(w), 1.0f / static_cast<f32>(h), 0.0f, 0.0f};
        gpu.set_uniform(m_fxaa_params, &fxaa_params);
        gpu.set_texture(m_s_src, 0, ldr);
        draw_fullscreen(gpu, ctx.view_id, m_shader);
    }
} // namespace star::rendering
