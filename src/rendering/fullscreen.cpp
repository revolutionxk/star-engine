#include "star/rendering/fullscreen.hpp"

#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_target.hpp"

namespace star::rendering {
    f32 flip_v(const graphics::Device& device) {
        return device.caps().origin_bottom_left ? 0.0f : 1.0f;
    }

    void bind_target(graphics::DeviceContext& gpu, const u32 view_id, const RenderTarget& target,
                     const graphics::ClearFlags clear) {
        bind_target(gpu, view_id, target.framebuffer(), target.width(), target.height());
        gpu.set_view_clear(view_id, clear, 0, 1.0f, 0);
    }

    void bind_target(graphics::DeviceContext& gpu, const u32 view_id, const Handle<graphics::Framebuffer> framebuffer,
                     const u32 width, const u32 height, const u32 y) {
        gpu.set_view_framebuffer(view_id, framebuffer);
        gpu.set_view_rect(view_id, 0, static_cast<u16>(y), static_cast<u16>(width), static_cast<u16>(height));
        gpu.set_view_clear(view_id, graphics::ClearFlags::None, 0, 1.0f, 0);
    }

    void draw_fullscreen(graphics::DeviceContext& gpu, const u32 view_id, const Handle<graphics::Shader> shader,
                         const graphics::BlendMode blend, const graphics::DepthTest depth_test) {
        static constexpr f32 TRIANGLE[6] = {-1.0f, -1.0f, 3.0f, -1.0f, -1.0f, 3.0f};
        gpu.set_pipeline_state({
            .blend_mode = blend,
            .cull = graphics::CullMode::None,
            .depth_test = depth_test,
            .depth_write = false,
        });
        gpu.set_transient_vertex_buffer(0, TRIANGLE, 3, graphics::VertexLayoutType::ScreenPos);
        gpu.submit(view_id, shader);
    }
} // namespace star::rendering
