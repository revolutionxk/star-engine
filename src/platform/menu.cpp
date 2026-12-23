#include "star/platform/menu.hpp"

#include "star/platform/input/key_names.hpp"

namespace star::platform {
#ifdef STAR_PLATFORM_MACOS
    constexpr const char* COMMAND_NAME = "Cmd ";
#else
    constexpr const char* COMMAND_NAME = "Ctrl ";
#endif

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
