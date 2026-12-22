#pragma once

#include <chrono>

#include <RmlUi/Core/SystemInterface.h>

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::ui {
    class UiSystem final : public Rml::SystemInterface {
      public:
        explicit UiSystem(platform::Window& window) : m_window(&window) {}

        void use(platform::Window& window) noexcept {
            m_window = &window;
        }

        double GetElapsedTime() override;
        bool LogMessage(Rml::Log::Type type, const Rml::String& message) override;
        void SetMouseCursor(const Rml::String& cursor_name) override;
        void SetClipboardText(const Rml::String& text) override;
        void GetClipboardText(Rml::String& text) override;
        void ActivateKeyboard(Rml::Vector2f caret_position, float line_height) override;
        void DeactivateKeyboard() override;

      private:
        platform::Window* m_window;
        std::chrono::steady_clock::time_point m_start{std::chrono::steady_clock::now()};
    };
} // namespace star::ui
