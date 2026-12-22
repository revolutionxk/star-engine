#pragma once

#include <functional>
#include <string>
#include <vector>

#include "star/platform/input/input.hpp"

namespace star::platform {
    struct Shortcut {
        KeyCode key{KeyCode::Unknown};
        bool command{false};
        bool shift{false};

        [[nodiscard]] bool matches(const KeyEvent& event) const noexcept;
    };

    [[nodiscard]] std::string describe(const Shortcut& shortcut);

    struct MenuItem {
        std::string label;
        std::function<void()> action{};
        Shortcut shortcut{};
        std::string icon{};
        bool enabled{true};
        bool checked{false};
        std::vector<MenuItem> items{};
    };

    struct Menu {
        std::string title;
        std::function<std::vector<MenuItem>()> items;
        bool is_application{false};
    };

    [[nodiscard]] const MenuItem* find_shortcut(const std::vector<MenuItem>& items, const KeyEvent& event);
} // namespace star::platform
