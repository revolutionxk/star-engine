#pragma once

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/pipeline_state.hpp"

namespace star::graphics {
    class Device;
    class DeviceContext;
    struct Framebuffer;
    struct Shader;
} // namespace star::graphics

namespace star::rendering {
    class RenderTarget;

    [[nodiscard]] f32 flip_v(const graphics::Device& device);

    void bind_target(graphics::DeviceContext& gpu, u32 view_id, const RenderTarget& target,
                     graphics::ClearFlags clear = graphics::ClearFlags::Color);
    void bind_target(graphics::DeviceContext& gpu, u32 view_id, Handle<graphics::Framebuffer> framebuffer, u32 width,
                     u32 height, u32 y = 0);

    void draw_fullscreen(graphics::DeviceContext& gpu, u32 view_id, Handle<graphics::Shader> shader,
                         graphics::BlendMode blend = graphics::BlendMode::Opaque,
                         graphics::DepthTest depth_test = graphics::DepthTest::None);
} // namespace star::rendering
