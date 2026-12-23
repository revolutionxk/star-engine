#include "ui_pass.hpp"

#include <RmlUi/Core/Context.h>

#include "star/rendering/fullscreen.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/canvas.hpp"
#include "star/ui/side_window.hpp"
#include "ui_renderer.hpp"

namespace star::ui {
    void UiPass::render(const rendering::RenderContext& ctx) {
        for (const auto& canvas : m_canvases) {
            const auto* viewport = canvas->viewport();
            const bool is_shown = !viewport || viewport->display_framebuffer().is_valid();
            if (is_shown && (viewport != nullptr) == (m_stage == Stage::Viewports) && !canvas->is_empty())
                draw(ctx, *canvas);
        }
    }

    void UiPass::draw(const rendering::RenderContext& ctx, Canvas& canvas) {
        draw(ctx, canvas, canvas.screen_at({}), canvas.target(),
             m_stage == Stage::Viewports ? canvas.viewport()->display_framebuffer() : canvas.framebuffer());
        for (auto* side : canvas.sides())
            draw(ctx, canvas, side->screen(), side->target(), side->framebuffer());
    }

    void UiPass::draw(const rendering::RenderContext& ctx, const Canvas& canvas, const Screen& screen,
                      const rendering::RenderTarget& target, const Handle<graphics::Framebuffer> destination) {
        if (!target.is_valid())
            return;

        auto& gpu = ctx.gpu;
        if (!m_s_src.is_valid()) {
            m_post_params = gpu.uniform("u_postParams", graphics::UniformType::Vec4);
            m_s_src = gpu.uniform("s_src", graphics::UniformType::Sampler);
        }

        const u32 paint = ctx.frame.views.acquire("Ui");
        rendering::bind_target(gpu, paint, target);
        gpu.set_view_clear(paint, graphics::ClearFlags::Color | graphics::ClearFlags::Stencil, 0, 1.0f, 0);
        gpu.keep_draw_order(paint, true);
        gpu.touch(paint);
        m_renderer.begin(gpu, paint, screen);
        canvas.context().Render();
        m_renderer.end();

        const u32 compose = ctx.frame.views.acquire("UiCompose");
        rendering::bind_target(gpu, compose, destination, target.width(), target.height());
        const Vector4 post{rendering::flip_v(ctx.frame.device), 0.0f, 0.0f, 0.0f};
        gpu.set_uniform(m_post_params, &post);
        gpu.set_texture(m_s_src, 0, target.color_texture());
        rendering::draw_fullscreen(gpu, compose, ctx.frame.resources.program(resources::BuiltinShader::Copy),
                                   graphics::BlendMode::Premultiplied);
    }
} // namespace star::ui
