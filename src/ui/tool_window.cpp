#include "star/ui/tool_window.hpp"

#include <utility>

#include "input_router.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/framebuffer.hpp"
#include "star/ui/ui.hpp"
#include "ui_renderer.hpp"
#include "ui_system.hpp"

namespace star::ui {
    ToolWindow::ToolWindow(Ui& ui, const std::string& name, const platform::WindowConfiguration& config)
        : m_ui(ui), m_device(ui.m_renderer->device()), m_input(platform::Input::create()),
          m_window(platform::Window::create()) {
        m_window->create(config);
        m_window->set_input(m_input.get());
        m_canvas = &ui.create_canvas(name, *m_window);
        m_router = std::make_unique<InputRouter>(*m_input, *m_window, *ui.m_system, ui.m_canvases);

        const auto size = m_window->size();
        fit(static_cast<u32>(size.x), static_cast<u32>(size.y));
        m_window->set_resize_callback([this](const u32 width, const u32 height) { fit(width, height); });
    }

    ToolWindow::~ToolWindow() {
        m_ui.m_system->use(m_ui.m_window);
        m_router.reset();
        m_ui.destroy_canvas(*m_canvas);
        m_device.destroy_framebuffer(m_framebuffer);
    }

    void ToolWindow::fit(const u32 width, const u32 height) {
        m_device.destroy_framebuffer(m_framebuffer);
        m_framebuffer =
            m_device.create_framebuffer({.width = width, .height = height, .window = m_window->native_handle()});
        m_canvas->show_on(m_framebuffer);
    }
} // namespace star::ui
