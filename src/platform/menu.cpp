#include "star/platform/menu.hpp"

namespace star::platform {
#ifdef STAR_PLATFORM_MACOS
    constexpr const char* COMMAND_NAME = "Cmd ";
#else
    constexpr const char* COMMAND_NAME = "Ctrl ";
#endif

    static std::string name_of(const KeyCode key) {
        const auto code = static_cast<u16>(key);
        const auto letter = static_cast<u16>(KeyCode::A);
        const auto digit = static_cast<u16>(KeyCode::Key0);
        if ((code >= letter && code < letter + 26) || (code >= digit && code < digit + 10))
            return std::string(1, static_cast<char>(code));
        if (code >= static_cast<u16>(KeyCode::F1) && code <= static_cast<u16>(KeyCode::F12))
            return "F" + std::to_string(code - static_cast<u16>(KeyCode::F1) + 1);
        switch (key) {
            case KeyCode::Delete:
                return "Del";
            case KeyCode::Escape:
                return "Esc";
            case KeyCode::Comma:
                return ",";
            case KeyCode::Space:
                return "Space";
            case KeyCode::Enter:
                return "Enter";
            default:
                return {};
        }
    }

    bool Shortcut::matches(const KeyEvent& event) const noexcept {
        return key != KeyCode::Unknown && event.key == key && event.command_pressed == command &&
               event.shift_pressed == shift && !event.alt_pressed;
    }

    std::string describe(const Shortcut& shortcut) {
        if (shortcut.key == KeyCode::Unknown)
            return {};
        return (shortcut.command ? COMMAND_NAME : std::string{}) + (shortcut.shift ? "Shift " : "") +
               name_of(shortcut.key);
    }

    const MenuItem* find_shortcut(const std::vector<MenuItem>& items, const KeyEvent& event) {
        for (const auto& item : items) {
            if (item.enabled && item.shortcut.matches(event))
                return &item;
            if (const auto* inner = find_shortcut(item.items, event))
                return inner;
        }
        return nullptr;
    }
} // namespace star::platform
