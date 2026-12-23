#include "ui_system.hpp"

#include <array>

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/FileInterface.h>

#include "css/declarations.hpp"
#include "css/presence.hpp"
#include "css/style_language.hpp"
#include "star/core/logger.hpp"
#include "star/platform/system.hpp"
#include "star/platform/window.hpp"

namespace star::ui {
    double UiSystem::GetElapsedTime() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - m_start).count();
    }

    bool UiSystem::LogMessage(const Rml::Log::Type type, const Rml::String& message) {
        switch (type) {
            case Rml::Log::LT_ERROR:
            case Rml::Log::LT_ASSERT:
                STAR_LOG_ERROR(LogCategory::Ui, "{}", message);
                break;
            case Rml::Log::LT_WARNING:
                STAR_LOG_WARN(LogCategory::Ui, "{}", message);
                break;
            default:
                STAR_LOG_DEBUG(LogCategory::Ui, "{}", message);
                break;
        }
        return type != Rml::Log::LT_ASSERT;
    }

    void UiSystem::SetMouseCursor(const Rml::String& cursor_name) {
        using platform::Cursor;
        static constexpr std::array<std::pair<std::string_view, Cursor>, 8> CURSORS{{
            {"pointer", Cursor::Pointer},
            {"text", Cursor::Text},
            {"move", Cursor::Move},
            {"resize", Cursor::ResizeHorizontal},
            {"resize-x", Cursor::ResizeHorizontal},
            {"resize-y", Cursor::ResizeVertical},
            {"cross", Cursor::Cross},
            {"unavailable", Cursor::Unavailable},
        }};
        const auto it =
            std::ranges::find(CURSORS, std::string_view{cursor_name}, &std::pair<std::string_view, Cursor>::first);
        m_screen.window->set_cursor(it != CURSORS.end() ? it->second : Cursor::Arrow);
    }

    void UiSystem::SetClipboardText(const Rml::String& text) {
        platform::set_clipboard_text(text);
    }

    void UiSystem::GetClipboardText(Rml::String& text) {
        text = platform::clipboard_text();
    }

    void UiSystem::ActivateKeyboard(const Rml::Vector2f caret_position, const float line_height) {
        m_screen.window->start_text_input(m_screen.to_window({caret_position.x, caret_position.y}),
                                          line_height * m_screen.scale);
    }

    void UiSystem::DeactivateKeyboard() {
        m_screen.window->stop_text_input();
    }

    void UiSystem::PlaySound(Rml::Element* element, const Rml::String& sound) {
        if (m_play)
            m_play(element->GetContext(), sound);
    }

    void UiSystem::TranslateStyleSheet(Rml::String& source, const Rml::String& path) {
        StyleLanguage language{[](const std::string& file) -> std::optional<std::string> {
            std::string contents;
            if (!Rml::GetFileInterface()->LoadFile(file, contents))
                return std::nullopt;
            return contents;
        }};
        source = language.translate(source, path);
        if (auto* presence = Presence::current())
            presence->read(source);
    }

    void UiSystem::TranslateDeclaration(const Rml::String& name, const Rml::String& value,
                                        Rml::Vector<Rml::Pair<Rml::String, Rml::String>>& declarations) {
        translate_declaration(name, value, declarations);
    }
} // namespace star::ui
