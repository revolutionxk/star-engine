#pragma once

#include <string>
#include <vector>

#include "star/ui/model.hpp"
#include "star/ui/tool_window.hpp"

namespace star::editor {
    struct Preferences;

    class SettingsWindow {
      public:
        SettingsWindow(ui::Ui& ui, Preferences& preferences);

        [[nodiscard]] ui::Canvas& canvas() const noexcept {
            return m_window.canvas();
        }

        [[nodiscard]] bool is_open() const noexcept {
            return m_window.is_open();
        }

        void focus() const {
            m_window.window().focus();
        }

      private:
        struct Theme {
            std::string id;
            std::string label;

            bool operator==(const Theme&) const = default;

            static void describe(auto&& member) {
                member("id", &Theme::id);
                member("label", &Theme::label);
            }
        };

        ui::ToolWindow m_window;
        ui::Value<std::vector<Theme>> m_themes;
    };
} // namespace star::editor
