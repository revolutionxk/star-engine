#include "star/platform/input/key_names.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace star::platform {
    constexpr std::array<std::pair<KeyCode, std::string_view>, 26> NAMED_KEYS{{
        {KeyCode::Up, "Up"},
        {KeyCode::Down, "Down"},
        {KeyCode::Left, "Left"},
        {KeyCode::Right, "Right"},
        {KeyCode::Space, "Space"},
        {KeyCode::Comma, ","},
        {KeyCode::Enter, "Enter"},
        {KeyCode::Tab, "Tab"},
        {KeyCode::Escape, "Esc"},
        {KeyCode::Backspace, "Backspace"},
        {KeyCode::Delete, "Del"},
        {KeyCode::LeftShift, "Left Shift"},
        {KeyCode::RightShift, "Right Shift"},
        {KeyCode::LeftControl, "Left Ctrl"},
        {KeyCode::RightControl, "Right Ctrl"},
        {KeyCode::LeftAlt, "Left Alt"},
        {KeyCode::RightAlt, "Right Alt"},
        {KeyCode::CapsLock, "Caps Lock"},
        {KeyCode::NumLock, "Num Lock"},
        {KeyCode::ScrollLock, "Scroll Lock"},
        {KeyCode::Insert, "Insert"},
        {KeyCode::Home, "Home"},
        {KeyCode::End, "End"},
        {KeyCode::PageUp, "Page Up"},
        {KeyCode::PageDown, "Page Down"},
        {KeyCode::Unknown, ""},
    }};

    static bool is_between(const KeyCode key, const KeyCode first, const KeyCode last) {
        return key >= first && key <= last;
    }

    const std::vector<KeyCode>& all_keys() {
        static const auto KEYS = [] {
            std::vector<KeyCode> keys;
            for (const auto [first, last] : {std::pair{KeyCode::A, KeyCode::Z}, std::pair{KeyCode::Key0, KeyCode::Key9},
                                             std::pair{KeyCode::F1, KeyCode::F12}})
                for (auto code = static_cast<u16>(first); code <= static_cast<u16>(last); ++code)
                    keys.push_back(static_cast<KeyCode>(code));
            for (const auto& [key, name] : NAMED_KEYS)
                if (key != KeyCode::Unknown)
                    keys.push_back(key);
            return keys;
        }();
        return KEYS;
    }

    std::string name_of(const KeyCode key) {
        if (is_between(key, KeyCode::A, KeyCode::Z) || is_between(key, KeyCode::Key0, KeyCode::Key9))
            return std::string(1, static_cast<char>(key));
        if (is_between(key, KeyCode::F1, KeyCode::F12))
            return "F" + std::to_string(static_cast<u16>(key) - static_cast<u16>(KeyCode::F1) + 1);
        const auto it = std::ranges::find(NAMED_KEYS, key, &std::pair<KeyCode, std::string_view>::first);
        return it != NAMED_KEYS.end() ? std::string{it->second} : std::string{};
    }

    KeyCode key_named(const std::string_view name) {
        const auto& keys = all_keys();
        const auto it = std::ranges::find(keys, name, [](const KeyCode key) { return name_of(key); });
        return it != keys.end() ? *it : KeyCode::Unknown;
    }
} // namespace star::platform
