#pragma once

#include "star/core/handle.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    struct Framebuffer;
} // namespace star::graphics

namespace star::platform {
    struct ImGuiScreen {
        Vector2 origin{};
        Vector2 size{};
        f32 scale{1.0f};
        Handle<graphics::Framebuffer> framebuffer{};
    };

    class IImGuiRenderer {
      public:
        virtual ~IImGuiRenderer() = default;
        virtual bool initialize() = 0;
        virtual void shutdown() = 0;
        virtual void render(u32 view_id, const ImGuiScreen& screen) = 0;
        virtual void reset(u32 width, u32 height) = 0;
        [[nodiscard]] virtual bool is_initialized() const = 0;
    };

} // namespace star::platform
