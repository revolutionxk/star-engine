#include "ui_pass.hpp"

#include "painting/frame.hpp"
#include "painting/frame_painter.hpp"
#include "star/rendering/viewport.hpp"
#include "star/ui/canvas.hpp"
#include "star/ui/side_window.hpp"

namespace star::ui {
    void UiPass::render(const rendering::RenderContext& ctx) {
        for (const auto& canvas : m_canvases) {
            const auto* viewport = canvas->viewport();
            if ((viewport != nullptr) != (m_stage == Stage::Viewports))
                continue;
            if (viewport) {
                if (viewport->display_framebuffer().is_valid())
                    m_painter.paint(ctx, canvas->frame(),
                                    {viewport->display_framebuffer(), viewport->color_texture(), canvas->width(),
                                     canvas->height()});
                continue;
            }
            m_painter.paint_window(ctx, canvas->frame(), canvas->framebuffer());
            for (const auto* side : canvas->sides())
                m_painter.paint_window(ctx, side->frame(), side->framebuffer());
        }
    }
} // namespace star::ui
