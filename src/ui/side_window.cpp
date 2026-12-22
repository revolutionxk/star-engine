#include "star/ui/side_window.hpp"

#include "star/ui/canvas.hpp"
#include "star/ui/ui.hpp"
#include "ui_renderer.hpp"
#include "ui_system.hpp"

namespace star::ui {
    SideWindow::SideWindow(Ui& ui, Canvas& canvas, const platform::WindowConfiguration& config)
        : m_ui(ui), m_canvas(canvas), m_output(ui.m_renderer->device(), ui.m_input, config),
          m_origin(canvas.add_side(*this)) {
        window().draw_like(canvas.window());
        follow_density();
    }

    SideWindow::~SideWindow() {
        m_ui.m_system->use(m_canvas.window());
        m_canvas.remove_side(*this);
    }

    void SideWindow::follow_density() const {
        window().set_origin(m_origin / m_canvas.window().pixel_density());
    }

    Screen SideWindow::screen() const {
        const f32 scale = window().pixel_density() / m_canvas.window().pixel_density();
        return {.window = &window(), .origin = m_origin, .size = window().size() / scale, .scale = scale};
    }

    const rendering::RenderTarget& SideWindow::target() {
        const auto size = window().size();
        Canvas::fit(m_target, m_ui.m_renderer->device(), static_cast<u32>(size.x), static_cast<u32>(size.y));
        return m_target;
    }
} // namespace star::ui
