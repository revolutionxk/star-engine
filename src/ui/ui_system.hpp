#pragma once

#include <chrono>
#include <functional>
#include <string>
#include <utility>

#include <RmlUi/Core/SystemInterface.h>

#include "star/ui/screen.hpp"

namespace star::ui {
    class UiSystem final : public Rml::SystemInterface {
      public:
        explicit UiSystem(platform::Window& window) : m_screen{.window = &window} {}

        void use(platform::Window& window) noexcept {
            m_screen = {.window = &window};
        }

        void use(const Screen& screen) noexcept {
            m_screen = screen;
        }

        double GetElapsedTime() override;
        bool LogMessage(Rml::Log::Type type, const Rml::String& message) override;
        void SetMouseCursor(const Rml::String& cursor_name) override;
        void SetClipboardText(const Rml::String& text) override;
        void GetClipboardText(Rml::String& text) override;
        void ActivateKeyboard(Rml::Vector2f caret_position, float line_height) override;
        void DeactivateKeyboard() override;
        void PlaySound(Rml::Element* element, const Rml::String& sound) override;
        void TranslateStyleSheet(Rml::String& source, const Rml::String& path) override;
        void TranslateDeclaration(const Rml::String& name, const Rml::String& value,
                                  Rml::Vector<Rml::Pair<Rml::String, Rml::String>>& declarations) override;

        void on_sound(std::function<void(const Rml::Context*, const std::string&)> play) {
            m_play = std::move(play);
        }

      private:
        std::function<void(const Rml::Context*, const std::string&)> m_play;
        Screen m_screen;
        std::chrono::steady_clock::time_point m_start{std::chrono::steady_clock::now()};
    };
} // namespace star::ui
