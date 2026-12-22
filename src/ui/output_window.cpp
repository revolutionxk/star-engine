#include "star/ui/output_window.hpp"

#include "star/graphics/device.hpp"
#include "star/graphics/framebuffer.hpp"

namespace star::ui {
    OutputWindow::OutputWindow(graphics::Device& device, platform::Input& input,
                               const platform::WindowConfiguration& config)
        : m_device(device), m_window(platform::Window::create()) {
        m_window->create(config);
        m_window->set_input(&input);
        const auto size = m_window->size();
        fit(static_cast<u32>(size.x), static_cast<u32>(size.y));
        m_window->set_resize_callback([this](const u32 width, const u32 height) { fit(width, height); });
    }

    OutputWindow::~OutputWindow() {
        m_device.destroy_framebuffer(m_framebuffer);
    }

    void OutputWindow::fit(const u32 width, const u32 height) {
        m_device.destroy_framebuffer(m_framebuffer);
        m_framebuffer =
            m_device.create_framebuffer({.width = width, .height = height, .window = m_window->native_handle()});
    }
} // namespace star::ui
