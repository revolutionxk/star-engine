#include "star/rendering/passes/picking_pass.hpp"

#include <algorithm>

#include "star/core/logger.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    PickingPass::PickingPass(graphics::Device& device, RenderSystem& render_system)
        : m_device(device), m_render_system(render_system) {}

    PickingPass::~PickingPass() {
        if (m_awaiting_readback)
            m_device.context()->finish_read(m_ready_frame);
        m_target.destroy();
        if (m_readback.is_valid()) {
            m_device.destroy_texture(m_readback);
            m_readback = {};
        }
    }

    void PickingPass::request(const u32 pixel_x, const u32 pixel_y) {
        m_pixel_x = pixel_x;
        m_pixel_y = pixel_y;
        m_request_pending = true;
    }

    void PickingPass::render(const RenderContext& ctx) {
        m_request_pending = false;

        const Viewport* viewport = ctx.frame.viewport;
        const RenderScene* scene = ctx.frame.scene;
        if (!viewport || !scene)
            return;

        const u32 width = viewport->width();
        const u32 height = viewport->height();
        if (width == 0 || height == 0)
            return;

        if (!m_target.is_valid() || m_target.width() != width || m_target.height() != height)
            m_target.create(m_device, width, height, {graphics::TextureFormat::RGBA8},
                            {.name = "Picking", .depth = true});
        if (!m_readback.is_valid())
            m_readback = m_device.create_readback_texture(1, 1);
        if (!m_target.is_valid() || !m_readback.is_valid())
            return;

        auto& gpu = ctx.gpu;

        constexpr u32 view = 240;
        gpu.set_view_framebuffer(view, m_target.framebuffer());
        gpu.set_view_rect(view, 0, 0, static_cast<u16>(width), static_cast<u16>(height));
        gpu.set_view_clear(view, graphics::ClearFlags::ColorDepth, 0x00000000, 1.0f, 0);
        m_render_system.draw_ids(gpu, view, viewport->projection_matrix() * viewport->view_matrix());
        m_ids = m_render_system.entities();

        const u16 px = static_cast<u16>(std::min(m_pixel_x, width - 1));
        const u16 py = static_cast<u16>(std::min(m_pixel_y, height - 1));

        constexpr u32 blit_view = 241;
        gpu.blit(blit_view, m_readback, 0, 0, m_target.color_texture(0), px, py, 1, 1);
        m_ready_frame = gpu.read_texture(m_readback, m_readback_pixel);
        m_awaiting_readback = true;
    }

    std::optional<u64> PickingPass::poll() {
        if (!m_awaiting_readback)
            return std::nullopt;

        const auto* context = m_device.context();
        if (!context || context->current_frame() < m_ready_frame)
            return std::nullopt;

        m_awaiting_readback = false;

        const u32 index = static_cast<u32>(m_readback_pixel[0]) | (static_cast<u32>(m_readback_pixel[1]) << 8) |
                          (static_cast<u32>(m_readback_pixel[2]) << 16);
        if (index == 0 || index > m_ids.size())
            return u64{0};
        return m_ids[index - 1];
    }
} // namespace star::rendering
