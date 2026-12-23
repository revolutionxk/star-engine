#include "star/rendering/passes/ibl_pass.hpp"

#include <algorithm>
#include <array>

#include "star/graphics/device.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::rendering {
    constexpr u32 DFG_SIZE = 128;
    constexpr u32 LARGEST_WIDTH = 512;
    constexpr std::array<u32, 5> PROBE_WIDTHS{256, 256, 256, 512, 512};

    IblPass::IblPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system)
        : m_device(device), m_resources(resources), m_render_system(render_system), m_atlas(device, resources) {}

    void IblPass::bake_dfg(const RenderContext& ctx) {
        if (!m_dfg.create(m_device, DFG_SIZE, DFG_SIZE, {graphics::TextureFormat::RG16F}, {.name = "Reflection table"}))
            return;
        m_post_params = ctx.gpu.uniform("u_postParams", graphics::UniformType::Vec4);
        const u32 view = ctx.frame.views.acquire("Dfg");
        bind_target(ctx.gpu, view, m_dfg);
        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};
        ctx.gpu.set_uniform(m_post_params, &post);
        draw_fullscreen(ctx.gpu, view, m_resources.program(resources::BuiltinShader::IblBrdf));
    }

    void IblPass::fit_atlas(const RenderContext& ctx) {
        const auto& sky = m_render_system.environment();
        const auto probes = static_cast<u32>(ctx.frame.scene ? ctx.frame.scene->reflection_probes.size() : 0);
        u32 width = sky.map.is_valid() ? std::min(sky.width, LARGEST_WIDTH) : 0;
        if (probes > 0)
            width = std::max(width, PROBE_WIDTHS[static_cast<std::size_t>(ctx.frame.quality.reflections)]);
        if (width > 0)
            m_atlas.fit(width, std::min(probes, MOST_REFLECTION_PROBES));
        else
            m_atlas.release();
    }

    void IblPass::render(const RenderContext& ctx) {
        if (!m_dfg.is_valid())
            bake_dfg(ctx);
        fit_atlas(ctx);

        const auto& sky = m_render_system.environment();
        const bool is_new = m_atlas.revision() != m_seen_atlas || !m_render_system.ibl().dfg.is_valid();
        if (!is_new && sky.map == m_baked_source && sky.revision == m_baked_revision)
            return;

        if (sky.map.is_valid())
            m_atlas.bake_sky(ctx, {.map = sky.map, .width = sky.width, .height = sky.height, .max_mip = sky.max_mip});
        const auto width = m_atlas.width();
        m_render_system.set_ibl({
            .environment = m_atlas.texture(),
            .dfg = m_dfg.color_texture(0),
            .levels = EnvironmentAtlas::LEVELS,
            .strips = m_atlas.strips(),
            .strip_pad = width > 0 ? 1.0f / static_cast<f32>(width) : 0.0f,
            .width = width,
        });
        m_seen_atlas = m_atlas.revision();
        m_baked_source = sky.map;
        m_baked_revision = sky.revision;
    }
} // namespace star::rendering
