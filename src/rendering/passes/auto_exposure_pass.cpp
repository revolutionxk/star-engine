#include "star/rendering/passes/auto_exposure_pass.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "star/graphics/device.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/shader.hpp"

namespace star::rendering {
    constexpr const char* FRAME_COUNTER = "exposure_frames";
    constexpr std::array EXPOSURE_TARGETS{"exposure_a", "exposure_b"};

    Handle<graphics::Texture> AutoExposurePass::previous(ViewResources& resources) {
        const u64 frames = resources.counter(FRAME_COUNTER);
        const auto* target = frames > 0 ? resources.find(EXPOSURE_TARGETS[(frames - 1) % 2]) : nullptr;
        return target ? target->color_texture(0) : Handle<graphics::Texture>{};
    }

    AutoExposurePass::AutoExposurePass(graphics::Device& device, resources::ResourceManager& resources,
                                       const PostProcessSettings& settings)
        : PostPass(device, resources, settings, resources::BuiltinShader::LumReduce) {}

    void AutoExposurePass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;

        m_lum_params = gpu.uniform("u_lumParams", UniformType::Vec4);
        m_exposure_params = gpu.uniform("u_exposureParams", UniformType::Vec4);
        m_s_src = gpu.uniform("s_src", UniformType::Sampler);
        m_s_lum = gpu.uniform("s_lum", UniformType::Sampler);
        m_s_prev = gpu.uniform("s_prev", UniformType::Sampler);
    }

    void AutoExposurePass::render(const RenderContext& ctx) {
        Viewport* viewport = ctx.frame.viewport;
        if (!m_settings.enabled || !m_settings.auto_exposure_enabled || !viewport)
            return;

        auto& gpu = ctx.gpu;
        if (!ensure_ready(gpu))
            return;

        const auto exposure_shader = m_resources.program(resources::BuiltinShader::Exposure);
        if (!exposure_shader.is_valid())
            return;

        auto& res = viewport->resources();
        const auto lit = res.texture(resource_names::LIT);
        if (!lit.is_valid())
            return;

        const Vector4 flip_only{flip_v(m_device), 0.0f, 0.0f, 0.0f};

        Handle<graphics::Texture> src = lit;
        u32 size = LUM_SIZE;
        char name[16];

        for (u32 step = 0; step <= REDUCE_STEPS; ++step) {
            std::snprintf(name, sizeof(name), "lum_%u", step);
            RenderTarget* target = res.target(name, size, size, graphics::TextureFormat::RGBA16F);
            if (!target)
                return;

            const u32 view = ctx.frame.views.acquire("LumReduce");
            bind_target(gpu, view, *target);
            gpu.set_uniform(m_post_params, &flip_only);

            const f32 spacing = 1.0f / static_cast<f32>(size * REDUCE_FACTOR);
            const Vector4 params{step == 0 ? 1.0f : 0.0f, spacing, spacing, 0.0f};
            gpu.set_uniform(m_lum_params, &params);
            gpu.set_texture(m_s_src, 0, src);
            draw_fullscreen(gpu, view, m_shader);

            src = target->color_texture(0);
            size /= REDUCE_FACTOR;
        }

        u64& frames = res.counter(FRAME_COUNTER);
        const RenderTarget* out = res.target(EXPOSURE_TARGETS[frames % 2], 1, 1, graphics::TextureFormat::RGBA16F);
        const RenderTarget* prev =
            res.target(EXPOSURE_TARGETS[(frames + 1) % 2], 1, 1, graphics::TextureFormat::RGBA16F);
        if (!out || !prev)
            return;

        const f32 speed = std::max(m_settings.exposure_speed, 0.0f);
        const f32 blend = 1.0f - std::exp(-ctx.frame.delta_time * speed);

        const u32 view = ctx.frame.views.acquire("Exposure");
        bind_target(gpu, view, *out);
        gpu.set_uniform(m_post_params, &flip_only);

        const Vector4 params{m_settings.exposure_min_ev, m_settings.exposure_max_ev, blend, frames == 0 ? 1.0f : 0.0f};
        gpu.set_uniform(m_exposure_params, &params);
        gpu.set_texture(m_s_lum, 0, src);
        gpu.set_texture(m_s_prev, 1, prev->color_texture(0));
        draw_fullscreen(gpu, view, exposure_shader);

        res.publish(resource_names::EXPOSURE, out->color_texture(0));
        ++frames;
    }
} // namespace star::rendering
