#pragma once

#include <memory>

#include "star/core/handle.hpp"
#include "star/platform/window.hpp"

namespace star::graphics {
    class Device;
    struct Framebuffer;
} // namespace star::graphics

namespace star::ui {
    class OutputWindow {
      public:
        OutputWindow(graphics::Device& device, platform::Input& input, const platform::WindowConfiguration& config);
        ~OutputWindow();

        OutputWindow(const OutputWindow&) = delete;
        OutputWindow& operator=(const OutputWindow&) = delete;

        [[nodiscard]] platform::Window& window() const noexcept {
            return *m_window;
        }

        [[nodiscard]] Handle<graphics::Framebuffer> framebuffer() const noexcept {
            return m_framebuffer;
        }

      private:
        void fit(u32 width, u32 height);

        graphics::Device& m_device;
        std::unique_ptr<platform::Window> m_window;
        Handle<graphics::Framebuffer> m_framebuffer;
    };
} // namespace star::ui
