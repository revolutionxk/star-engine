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

    void PickingPass::request(const Area& area) {
        m_area = area;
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
        const u32 left = std::min(m_area.x, width - 1);
        const u32 top = std::min(m_area.y, height - 1);
        const u32 columns = std::clamp(m_area.width, 1u, width - left);
        const u32 rows = std::clamp(m_area.height, 1u, height - top);
        if (!m_readback.is_valid() || m_readback_area.width != columns || m_readback_area.height != rows) {
            if (m_readback.is_valid())
                m_device.destroy_texture(m_readback);
            m_readback = m_device.create_readback_texture(static_cast<u16>(columns), static_cast<u16>(rows),
                                                          graphics::TextureFormat::RGBA8);
            m_readback_area = {.width = columns, .height = rows};
        }
        if (!m_target.is_valid() || !m_readback.is_valid())
            return;

        auto& gpu = ctx.gpu;

        constexpr u32 view = 240;
        gpu.set_view_framebuffer(view, m_target.framebuffer());
        gpu.set_view_rect(view, 0, 0, static_cast<u16>(width), static_cast<u16>(height));
        gpu.set_view_clear(view, graphics::ClearFlags::ColorDepth, 0x00000000, 1.0f, 0);
        m_render_system.draw_ids(gpu, view, viewport->projection_matrix() * viewport->view_matrix());
        m_ids = m_render_system.entities();

        constexpr u32 blit_view = 241;
        gpu.blit(blit_view, m_readback, 0, 0, m_target.color_texture(0), static_cast<u16>(left), static_cast<u16>(top),
                 static_cast<u16>(columns), static_cast<u16>(rows));
        m_pixels.resize(std::size_t{columns} * rows * 4);
        m_ready_frame = gpu.read_texture(m_readback, m_pixels.data());
        m_awaiting_readback = true;
    }

    std::optional<std::vector<u64>> PickingPass::poll() {
        if (!m_awaiting_readback)
            return std::nullopt;

        const auto* context = m_device.context();
        if (!context || context->current_frame() < m_ready_frame)
            return std::nullopt;

        m_awaiting_readback = false;

        std::vector<u32> found;
        for (std::size_t i = 0; i < m_pixels.size(); i += 4) {
            const u32 index = static_cast<u32>(m_pixels[i]) | (static_cast<u32>(m_pixels[i + 1]) << 8) |
                              (static_cast<u32>(m_pixels[i + 2]) << 16);
            if (index != 0 && index <= m_ids.size() && (found.empty() || found.back() != index))
                found.push_back(index);
        }
        std::ranges::sort(found);
        found.erase(std::ranges::unique(found).begin(), found.end());

        std::vector<u64> entities;
        for (const u32 index : found)
            entities.push_back(m_ids[index - 1]);
        return entities;
    }
} // namespace star::rendering
