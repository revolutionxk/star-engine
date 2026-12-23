#include "star/rendering/passes/cloud_pass.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "star/rendering/fullscreen.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/sky/cloud_layer.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using graphics::Sampling;
    using graphics::TextureFormat;
    using graphics::UniformType;
    using resources::BuiltinShader;

    constexpr f32 STEADINESS = 0.92f;
    constexpr u32 SHAKES = 64;

    struct CloudDetail {
        u32 share;
        CloudSteps steps;
    };

    constexpr std::array<CloudDetail, 5> CLOUD_DETAILS{
        {{}, {4, {28.0f, 3.0f}}, {3, {40.0f, 4.0f}}, {2, {56.0f, 5.0f}}, {2, {96.0f, 6.0f}}}};

    CloudPass::CloudPass(resources::ResourceManager& resources, RenderSystem& render_system)
        : m_resources(resources), m_render_system(render_system) {}

    void CloudPass::render(const RenderContext& ctx) {
        auto* viewport = ctx.frame.viewport;
        auto& layer = m_render_system.clouds();
        const auto detail = ctx.frame.quality.clouds;
        const bool is_capture = ctx.frame.view && ctx.frame.view->is_capture;
        if (!layer.look() || detail == Detail::Off || is_capture || !viewport || !viewport->has_camera() ||
            !shows_light(viewport->mode()) || !layer.prepare(ctx))
            return;

        const auto& [share, steps] = CLOUD_DETAILS[static_cast<std::size_t>(detail)];
        auto& images = viewport->resources();
        const u32 width = (viewport->render_width() + share - 1) / share;
        const u32 height = (viewport->render_height() + share - 1) / share;
        u64& frames = images.counter("cloud_frames");
        const bool is_even = frames % 2 == 0;
        const auto* now = images.target("clouds_now", width, height, TextureFormat::RGBA16F);
        const auto* steady = images.target(is_even ? "clouds_a" : "clouds_b", width, height, TextureFormat::RGBA16F);
        const auto* before = images.target(is_even ? "clouds_b" : "clouds_a", width, height, TextureFormat::RGBA16F);
        if (!now || !steady || !before)
            return;

        auto& gpu = ctx.gpu;
        if (!m_view.is_valid()) {
            m_view = gpu.uniform("u_cloudView", UniformType::Vec4);
            m_s_depth = gpu.uniform("s_depth", UniformType::Sampler);
            m_s_now = gpu.uniform("s_cloudsNow", UniformType::Sampler);
            m_s_before = gpu.uniform("s_cloudsBefore", UniformType::Sampler);
        }
        const bool is_inside = viewport->camera_position().y > layer.look()->height;
        const auto start = [&](const u32 view, const RenderTarget& target) {
            bind_target(gpu, view, target, graphics::ClearFlags::None);
            m_render_system.describe_view(gpu, view, *viewport);
            const Vector4 look{1.0f / static_cast<f32>(width), 1.0f / static_cast<f32>(height),
                               std::fmod(static_cast<f32>(frames % SHAKES) * 0.6180340f, 1.0f),
                               frames > 0 && viewport->has_history() ? STEADINESS : 0.0f};
            gpu.set_uniform(m_view, &look);
            m_render_system.bind_lighting(gpu, *viewport);
            layer.bind(gpu, m_render_system.sun(), steps, is_inside);
        };

        const u32 march = ctx.frame.views.acquire("Clouds");
        start(march, *now);
        gpu.set_texture(m_s_depth, 2, images.texture(resource_names::DEPTH), Sampling::Point);
        draw_fullscreen(gpu, march, m_resources.program(BuiltinShader::Clouds));

        const u32 blend = ctx.frame.views.acquire("CloudsSteady");
        start(blend, *steady);
        gpu.set_texture(m_s_now, 2, now->color_texture());
        gpu.set_texture(m_s_before, 0, before->color_texture());
        draw_fullscreen(gpu, blend, m_resources.program(BuiltinShader::CloudsSteady));

        const u32 mix = ctx.frame.views.acquire("CloudsMix");
        viewport->bind_overlay(gpu, mix);
        m_render_system.describe_view(gpu, mix, *viewport);
        gpu.set_texture(m_s_now, 2, steady->color_texture());
        draw_fullscreen(gpu, mix, m_resources.program(BuiltinShader::CloudsMix), graphics::BlendMode::Premultiplied,
                        is_inside ? graphics::DepthTest::None : graphics::DepthTest::LessEqual);
        ++frames;
    }
} // namespace star::rendering
