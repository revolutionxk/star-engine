#pragma once

#include <memory>
#include <string>

#include "star/ui/output_window.hpp"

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
            return m_output.window();
        }

        [[nodiscard]] bool is_open() const noexcept {
            return window().is_open();
        }

      private:
        Ui& m_ui;
        std::unique_ptr<platform::Input> m_input;
        OutputWindow m_output;
        Canvas* m_canvas{nullptr};
        std::unique_ptr<InputRouter> m_router;
    };
} // namespace star::ui
