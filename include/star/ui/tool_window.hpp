#pragma once

#include <memory>
#include <string>

#include "star/core/handle.hpp"
#include "star/platform/window.hpp"

namespace star::graphics {
    class Device;
    struct Framebuffer;
} // namespace star::graphics

namespace star::ui {
    class Canvas;
    class InputRouter;
    class Ui;

    class ToolWindow {
      public:
        ToolWindow(Ui& ui, const std::string& name, const platform::WindowConfiguration& config);
        ~ToolWindow();

        ToolWindow(const ToolWindow&) = delete;
        ToolWindow& operator=(const ToolWindow&) = delete;

        [[nodiscard]] Canvas& canvas() const noexcept {
            return *m_canvas;
        }

        [[nodiscard]] platform::Window& window() const noexcept {
            return *m_window;
        }

        [[nodiscard]] bool is_open() const noexcept {
            return m_window->is_open();
        }

      private:
        void fit(u32 width, u32 height);

        Ui& m_ui;
        graphics::Device& m_device;
        std::unique_ptr<platform::Input> m_input;
        std::unique_ptr<platform::Window> m_window;
        Handle<graphics::Framebuffer> m_framebuffer;
        Canvas* m_canvas{nullptr};
        std::unique_ptr<InputRouter> m_router;
    };
} // namespace star::ui
