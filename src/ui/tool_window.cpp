#include "star/ui/tool_window.hpp"

#include "input_router.hpp"
#include "star/ui/ui.hpp"
#include "ui_renderer.hpp"
#include "ui_system.hpp"

namespace star::ui {
    ToolWindow::ToolWindow(Ui& ui, const std::string& name, const platform::WindowConfiguration& config)
        : m_ui(ui), m_input(platform::Input::create()), m_output(ui.m_renderer->device(), *m_input, config),
          m_canvas(&ui.create_canvas(name, window())),
          m_router(std::make_unique<InputRouter>(*m_input, window(), *ui.m_system, ui.m_canvases)) {
        m_canvas->show_on(m_output);
    }

    ToolWindow::~ToolWindow() {
        m_ui.m_system->use(m_ui.m_window);
        m_router.reset();
        m_ui.destroy_canvas(*m_canvas);
    }
} // namespace star::ui
