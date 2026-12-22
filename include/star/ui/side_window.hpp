#pragma once

#include "star/rendering/render_target.hpp"
#include "star/ui/output_window.hpp"
#include "star/ui/screen.hpp"

namespace star::ui {
    class Canvas;
    class Ui;

    class SideWindow {
      public:
        static constexpr f32 STRIDE = 65536.0f;

        SideWindow(Ui& ui, Canvas& canvas, const platform::WindowConfiguration& config);
        ~SideWindow();

        SideWindow(const SideWindow&) = delete;
        SideWindow& operator=(const SideWindow&) = delete;

        [[nodiscard]] platform::Window& window() const noexcept {
            return m_output.window();
        }

        [[nodiscard]] Handle<graphics::Framebuffer> framebuffer() const noexcept {
            return m_output.framebuffer();
        }

        [[nodiscard]] Screen screen() const;
        [[nodiscard]] const rendering::RenderTarget& target();

      private:
        friend class Canvas;

        void follow_density() const;

        Ui& m_ui;
        Canvas& m_canvas;
        OutputWindow m_output;
        rendering::RenderTarget m_target;
        Vector2 m_origin{};
    };
} // namespace star::ui
