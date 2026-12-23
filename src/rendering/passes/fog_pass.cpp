#include "star/rendering/passes/fog_pass.hpp"

#include <array>
#include <cmath>

#include "star/graphics/device.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using graphics::TextureFormat;
    using resources::BuiltinShader;

    struct FogGrid {
        u32 columns;
        u32 rows;
        u32 slices;
    };

    constexpr std::array<FogGrid, 5> FOG_GRIDS{{{}, {96, 54, 48}, {128, 72, 64}, {160, 90, 64}, {240, 135, 96}}};
    constexpr u32 CELLS_PER_GROUP = 8;
    constexpr u32 SLICES_PER_GROUP = 4;
    constexpr f32 STEADINESS = 0.93f;
    constexpr u32 SHAKES = 64;

    FogPass::FogPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system)
        : m_device(device), m_resources(resources), m_render_system(render_system) {}

    void FogPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        using graphics::UniformType;
        if (m_air.is_valid())
            return;
        m_air = gpu.uniform("u_fogAir", UniformType::Vec4);
        m_color = gpu.uniform("u_fogColor", UniformType::Vec4);
        m_noise = gpu.uniform("u_fogNoise", UniformType::Vec4);
        m_s_before = gpu.uniform("s_fogBefore", UniformType::Sampler);
        m_s_lit = gpu.uniform("s_fogLit", UniformType::Sampler);
    }

    void FogPass::render(const RenderContext& ctx) {
        m_render_system.set_fog({});
        auto* viewport = ctx.frame.viewport;
        const Detail detail = ctx.frame.quality.fog;
        if (detail == Detail::Off || !viewport || !viewport->has_camera() || !ctx.frame.scene ||
            !ctx.frame.scene->fog || !m_device.caps().supports_compute_shaders)
            return;
        const auto light_program = m_resources.program(BuiltinShader::FogLight);
        const auto sum_program = m_resources.program(BuiltinShader::FogSum);
        if (!light_program.is_valid() || !sum_program.is_valid())
            return;

        const auto [columns, rows, slices] = FOG_GRIDS[static_cast<std::size_t>(detail)];
        auto& images = viewport->resources();
        const auto volume = [&](const std::string_view id) {
            return images.volume(id, columns, rows, slices, TextureFormat::RGBA16F);
        };
        u64& frames = images.counter("fog_frames");
        const auto lit = volume(frames % 2 == 0 ? "fog_lit_a" : "fog_lit_b");
        const auto before = volume(frames % 2 == 0 ? "fog_lit_b" : "fog_lit_a");
        const auto sum = volume("fog_sum");
        if (!lit.is_valid() || !before.is_valid() || !sum.is_valid())
            return;

        auto& gpu = ctx.gpu;
        resolve_uniforms(gpu);
        const auto& fog = *ctx.frame.scene->fog;
        m_render_system.set_fog({.distance = fog.distance, .columns = columns, .rows = rows, .slices = slices});
        const u32 across = (columns + CELLS_PER_GROUP - 1) / CELLS_PER_GROUP;
        const u32 down = (rows + CELLS_PER_GROUP - 1) / CELLS_PER_GROUP;
        const Vector4 air{fog.density, fog.base_height, fog.thinning, fog.scattering};
        const Vector4 color{fog.color.x, fog.color.y, fog.color.z,
                            frames > 0 && viewport->has_history() ? STEADINESS : 0.0f};
        const auto shake = static_cast<f32>(frames % SHAKES);
        const Vector4 noise{std::fmod(0.5f + shake * 0.7548777f, 1.0f), std::fmod(0.5f + shake * 0.5698403f, 1.0f),
                            std::fmod(0.5f + shake * 0.6180340f, 1.0f), fog.ambient};

        m_render_system.describe_view(gpu, ctx.view_id, *viewport);
        gpu.set_uniform(m_air, &air);
        gpu.set_uniform(m_color, &color);
        gpu.set_uniform(m_noise, &noise);
        m_render_system.bind_lighting(gpu, *viewport);
        gpu.set_texture(m_s_before, 0, before);
        gpu.set_image(1, lit, graphics::ImageAccess::Write, TextureFormat::RGBA16F);
        gpu.dispatch(ctx.view_id, light_program, across, down, slices / SLICES_PER_GROUP);

        const u32 view = ctx.frame.views.acquire("FogSum");
        m_render_system.describe_view(gpu, view, *viewport);
        gpu.set_texture(m_s_lit, 0, lit);
        gpu.set_image(1, sum, graphics::ImageAccess::Write, TextureFormat::RGBA16F);
        gpu.dispatch(view, sum_program, across, down, 1);

        images.publish(resource_names::FOG, sum);
        ++frames;
    }

    void FogSkyPass::render(const RenderContext& ctx) {
        auto* viewport = ctx.frame.viewport;
        const auto fog = viewport ? viewport->resources().texture(resource_names::FOG) : Handle<graphics::Texture>{};
        const bool has_sky =
            ctx.frame.scene && (ctx.frame.scene->atmosphere || m_render_system.environment().map.is_valid());
        if (!fog.is_valid() || !has_sky || !shows_light(viewport->mode()))
            return;

        if (!m_s_fog.is_valid())
            m_s_fog = ctx.gpu.uniform("s_fog", graphics::UniformType::Sampler);
        viewport->bind_overlay(ctx.gpu, ctx.view_id);
        m_render_system.describe_view(ctx.gpu, ctx.view_id, *viewport);
        ctx.gpu.set_texture(m_s_fog, 11, fog);
        draw_fullscreen(ctx.gpu, ctx.view_id, m_resources.program(BuiltinShader::FogSky),
                        graphics::BlendMode::Premultiplied, graphics::DepthTest::LessEqual);
    }
} // namespace star::rendering
