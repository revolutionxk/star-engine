#include "star/rendering/passes/scene_passes.hpp"

#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    static bool has_something_to_draw(const FrameContext& frame) {
        return frame.scene && frame.scene->active && frame.viewport && frame.viewport->has_camera();
    }

    void GeometryPass::render(const RenderContext& ctx) {
        if (!has_something_to_draw(ctx.frame))
            return;
        ctx.frame.viewport->bind_geometry(ctx.gpu, ctx.view_id);
        if (ctx.frame.viewport->mode() == ViewMode::Wireframe)
            ctx.gpu.touch(ctx.view_id);
        else
            m_render_system.draw_geometry(ctx.gpu, ctx.view_id, *ctx.frame.viewport);
    }

    void OpaquePass::render(const RenderContext& ctx) {
        if (!ctx.frame.viewport)
            return;
        ctx.frame.viewport->bind(ctx.gpu, ctx.view_id);
        if (has_something_to_draw(ctx.frame))
            m_render_system.draw_opaque(ctx.gpu, ctx.view_id, *ctx.frame.viewport);
    }

    void TransparentPass::render(const RenderContext& ctx) {
        if (!has_something_to_draw(ctx.frame))
            return;
        ctx.frame.viewport->bind_overlay(ctx.gpu, ctx.view_id);
        m_render_system.draw_transparent(ctx.gpu, ctx.view_id, *ctx.frame.viewport);
    }

    void EdgesPass::render(const RenderContext& ctx) {
        if (!has_something_to_draw(ctx.frame) || ctx.frame.viewport->mode() != ViewMode::LitWithEdges)
            return;
        ctx.frame.viewport->bind_overlay(ctx.gpu, ctx.view_id);
        m_render_system.draw_edges(ctx.gpu, ctx.view_id, *ctx.frame.viewport);
    }
} // namespace star::rendering
