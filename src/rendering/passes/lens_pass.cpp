#include "star/rendering/passes/lens_pass.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using graphics::Sampling;
    using graphics::TextureFormat;
    using resources::BuiltinShader;

    constexpr f32 SENSOR_HEIGHT = 0.024f;
    constexpr f32 WIDEST_BLUR = 0.028f;
    constexpr u32 SPREAD_SHARE = 16;
    constexpr std::array<f32, 5> FOCUS_TAPS{0.0f, 20.0f, 32.0f, 48.0f, 80.0f};
    constexpr f32 SHUTTER = 1.0f / 48.0f;
    constexpr f32 TILES_ALONG_HEIGHT = 40.0f;
    constexpr std::array<f32, 5> MOTION_TAPS{0.0f, 6.0f, 10.0f, 16.0f, 28.0f};

    static const CameraSnapshot* lens_of(const FrameContext& frame, const PostProcessSettings& settings) {
        const bool sees_the_game = frame.view && !frame.view->camera && !frame.view->is_capture;
        if (!settings.enabled || !sees_the_game || !frame.viewport || !shows_light(frame.viewport->mode()) ||
            !frame.scene || !frame.scene->primary_camera)
            return nullptr;
        return &*frame.scene->primary_camera;
    }

    FocusPass::FocusPass(graphics::Device& device, resources::ResourceManager& resources,
                         const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, BuiltinShader::FocusMix), m_render_system(render_system) {}

    void FocusPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;
        m_focus = gpu.uniform("u_focus", UniformType::Vec4);
        m_size = gpu.uniform("u_focusSize", UniformType::Vec4);
        m_s_color = gpu.uniform("s_color", UniformType::Sampler);
        m_s_depth = gpu.uniform("s_depth", UniformType::Sampler);
        m_s_blurred = gpu.uniform("s_blurred", UniformType::Sampler);
        m_s_spread = gpu.uniform("s_spread", UniformType::Sampler);
    }

    static f32 blur_far_away(const CameraSnapshot& lens, const f32 height) {
        const f32 focal_length = SENSOR_HEIGHT * 0.5f / std::tan(radians(lens.fov_y) * 0.5f);
        const f32 focus = std::max(lens.focus_distance, focal_length * 1.05f);
        const f32 circle = focal_length * focal_length / (std::max(lens.aperture, 0.05f) * (focus - focal_length));
        return circle / SENSOR_HEIGHT * height * 0.5f;
    }

    void FocusPass::render(const RenderContext& ctx) {
        const auto* lens = lens_of(ctx.frame, m_settings);
        const auto detail = ctx.frame.quality.depth_of_field;
        if (!lens || !lens->has_depth_of_field || detail == Detail::Off || !ensure_ready(ctx.gpu))
            return;

        auto& gpu = ctx.gpu;
        auto& viewport = *ctx.frame.viewport;
        auto& images = viewport.resources();
        const u32 width = viewport.width();
        const u32 height = viewport.height();
        const u32 half_width = (width + 1) / 2;
        const u32 half_height = (height + 1) / 2;
        const auto* prepared = images.target("focus_prepared", half_width, half_height, TextureFormat::RGBA16F);
        const auto* spread = images.target("focus_spread", half_width / SPREAD_SHARE + 1,
                                           half_height / SPREAD_SHARE + 1, TextureFormat::R16F);
        const auto* gathered = images.target("focus_gathered", half_width, half_height, TextureFormat::RGBA16F);
        const auto* out = images.target("focus", width, height, TextureFormat::RGBA16F);
        if (!prepared || !spread || !gathered || !out)
            return;

        const auto lit = images.texture(resource_names::LIT);
        const auto depth = images.texture(resource_names::DEPTH);
        const auto rows = static_cast<f32>(half_height);
        const Vector4 focus{blur_far_away(*lens, rows), lens->focus_distance, std::max(rows * WIDEST_BLUR, 2.0f),
                            FOCUS_TAPS[static_cast<std::size_t>(detail)]};
        const auto draw = [&](const RenderTarget& target, const BuiltinShader shader) {
            const u32 view = ctx.frame.views.acquire(name());
            bind_target(gpu, view, target, graphics::ClearFlags::None);
            m_render_system.describe_output(gpu, view, viewport);
            const Vector4 size{1.0f / static_cast<f32>(target.width()), 1.0f / static_cast<f32>(target.height()),
                               1.0f / static_cast<f32>(half_width), 1.0f / rows};
            gpu.set_uniform(m_focus, &focus);
            gpu.set_uniform(m_size, &size);
            draw_fullscreen(gpu, view, m_resources.program(shader));
        };

        gpu.set_texture(m_s_color, 0, lit);
        gpu.set_texture(m_s_depth, 1, depth, Sampling::Point);
        draw(*prepared, BuiltinShader::FocusPrepare);

        gpu.set_texture(m_s_blurred, 0, prepared->color_texture(), Sampling::Point);
        draw(*spread, BuiltinShader::FocusSpread);

        gpu.set_texture(m_s_blurred, 0, prepared->color_texture());
        gpu.set_texture(m_s_spread, 1, spread->color_texture());
        draw(*gathered, BuiltinShader::FocusGather);

        gpu.set_texture(m_s_color, 0, lit);
        gpu.set_texture(m_s_depth, 1, depth, Sampling::Point);
        gpu.set_texture(m_s_blurred, 2, gathered->color_texture());
        draw(*out, BuiltinShader::FocusMix);
        images.publish(resource_names::LIT, out->color_texture());
    }

    MotionBlurPass::MotionBlurPass(graphics::Device& device, resources::ResourceManager& resources,
                                   const PostProcessSettings& settings, RenderSystem& render_system)
        : PostPass(device, resources, settings, BuiltinShader::MotionBlur), m_render_system(render_system) {}

    void MotionBlurPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;
        m_motion = gpu.uniform("u_motion", UniformType::Vec4);
        m_tiles = gpu.uniform("u_motionTiles", UniformType::Vec4);
        m_s_color = gpu.uniform("s_color", UniformType::Sampler);
        m_s_velocity = gpu.uniform("s_velocity", UniformType::Sampler);
        m_s_depth = gpu.uniform("s_depth", UniformType::Sampler);
        m_s_tiles = gpu.uniform("s_tiles", UniformType::Sampler);
    }

    void MotionBlurPass::render(const RenderContext& ctx) {
        const auto* lens = lens_of(ctx.frame, m_settings);
        const auto detail = ctx.frame.quality.motion_blur;
        if (!lens || lens->motion_blur <= 0.0f || detail == Detail::Off || !ctx.frame.viewport->has_history() ||
            ctx.frame.delta_time <= 0.0f || !ensure_ready(ctx.gpu))
            return;

        auto& gpu = ctx.gpu;
        auto& viewport = *ctx.frame.viewport;
        auto& images = viewport.resources();
        const auto width = static_cast<f32>(viewport.width());
        const auto height = static_cast<f32>(viewport.height());
        const f32 tile = std::ceil(height / TILES_ALONG_HEIGHT);
        const auto columns = static_cast<u32>(std::ceil(width / tile));
        const auto rows = static_cast<u32>(std::ceil(height / tile));
        const auto* fastest = images.target("motion_tiles", columns, rows, TextureFormat::RG16F);
        const auto* around = images.target("motion_spread", columns, rows, TextureFormat::RG16F);
        const auto* out = images.target("motion", viewport.width(), viewport.height(), TextureFormat::RGBA16F);
        if (!fastest || !around || !out)
            return;

        const auto lit = images.texture(resource_names::LIT);
        const auto depth = images.texture(resource_names::DEPTH);
        const auto velocity = images.texture(resource_names::VELOCITY);
        const Vector4 motion{lens->motion_blur * SHUTTER / ctx.frame.delta_time, tile,
                             MOTION_TAPS[static_cast<std::size_t>(detail)], 0.0f};
        const auto draw = [&](const RenderTarget& target, const BuiltinShader shader, const Vector4& tiles) {
            const u32 view = ctx.frame.views.acquire(name());
            bind_target(gpu, view, target, graphics::ClearFlags::None);
            m_render_system.describe_output(gpu, view, viewport);
            gpu.set_uniform(m_motion, &motion);
            gpu.set_uniform(m_tiles, &tiles);
            draw_fullscreen(gpu, view, m_resources.program(shader));
        };
        const Vector4 on_screen{tile / width, tile / height, 0.0f, 0.0f};
        const Vector4 on_tiles{1.0f / static_cast<f32>(columns), 1.0f / static_cast<f32>(rows), 0.0f, 0.0f};

        gpu.set_texture(m_s_velocity, 0, velocity, Sampling::Point);
        gpu.set_texture(m_s_depth, 1, depth, Sampling::Point);
        draw(*fastest, BuiltinShader::MotionTiles, on_screen);

        gpu.set_texture(m_s_tiles, 0, fastest->color_texture(), Sampling::Point);
        draw(*around, BuiltinShader::MotionSpread, on_tiles);

        gpu.set_texture(m_s_color, 0, lit);
        gpu.set_texture(m_s_velocity, 1, velocity, Sampling::Point);
        gpu.set_texture(m_s_depth, 2, depth, Sampling::Point);
        gpu.set_texture(m_s_tiles, 3, around->color_texture(), Sampling::Point);
        draw(*out, BuiltinShader::MotionBlur, on_screen);
        images.publish(resource_names::LIT, out->color_texture());
    }
} // namespace star::rendering
