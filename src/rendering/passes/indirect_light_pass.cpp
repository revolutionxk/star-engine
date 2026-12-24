#include "star/rendering/passes/indirect_light_pass.hpp"

#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/indirect/sky_map.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    constexpr u32 SOFT_LEVEL = 2;

    IndirectLightPass::IndirectLightPass(graphics::Device& device, const resources::ResourceManager& resources,
                                         RenderSystem& render_system, JobSystem& jobs)
        : m_device(device), m_render_system(render_system), m_light(device, resources, &jobs) {}

    IndirectLightPass::~IndirectLightPass() {
        if (m_is_reading)
            m_device.context()->finish_read(m_ready_frame);
        if (m_readback.is_valid())
            m_device.destroy_texture(m_readback);
    }

    void IndirectLightPass::follow_sky(const RenderContext& ctx) {
        const auto& environment = m_render_system.environment();
        const auto& ibl = m_render_system.ibl();
        if (!environment.map.is_valid() || !ibl.is_valid()) {
            if (const auto ambient = m_render_system.ambient(); !m_sky || ambient != m_seen_ambient) {
                m_sky = std::make_shared<const SkyMap>(ambient, ambient * RenderSystem::GROUND_SHARE);
                m_seen_ambient = ambient;
                m_seen_map = {};
            }
            return;
        }

        const u32 width = ibl.width;
        const u32 height = width / 2;
        if (m_is_reading) {
            if (ctx.gpu.current_frame() < m_ready_frame)
                return;
            m_is_reading = false;
            m_sky = std::make_shared<const SkyMap>(m_readback_width, m_readback_width / 2, m_pixels, m_seen_intensity);
        }
        if (environment.map == m_seen_map && environment.revision == m_seen_revision &&
            environment.intensity == m_seen_intensity)
            return;

        if (m_readback_width != width) {
            if (m_readback.is_valid())
                m_device.destroy_texture(m_readback);
            m_readback = m_device.create_readback_texture(static_cast<u16>(width), static_cast<u16>(height),
                                                          graphics::TextureFormat::RGBA16F);
            m_readback_width = width;
            m_pixels.assign(static_cast<std::size_t>(width) * height * 4, 0);
        }
        ctx.gpu.blit(ctx.view_id, m_readback, 0, 0, ibl.environment, 0, static_cast<u16>(SOFT_LEVEL * height),
                     static_cast<u16>(width), static_cast<u16>(height));
        m_ready_frame = ctx.gpu.read_texture(m_readback, m_pixels.data());
        m_is_reading = true;
        m_seen_map = environment.map;
        m_seen_revision = environment.revision;
        m_seen_intensity = environment.intensity;
        m_seen_ambient = {-1.0f, -1.0f, -1.0f};
    }

    void IndirectLightPass::render(const RenderContext& ctx) {
        if (!ctx.frame.scene || m_updated_in == ctx.frame.frame_index)
            return;
        m_updated_in = ctx.frame.frame_index;

        const auto& scene = *ctx.frame.scene;
        if (!scene.light_volumes.empty())
            follow_sky(ctx);
        if (ctx.frame.viewport)
            m_light.look_from(ctx.frame.viewport->camera_position());
        m_light.update(scene, m_sky, ctx.frame.quality.indirect_light);
        m_render_system.set_indirect_light(m_light.atlas().is_valid() ? &m_light : nullptr);
    }
} // namespace star::rendering
