#pragma once

#include "star/platform/menu.hpp"

namespace star::platform::macos {
    void set_menu_bar(std::vector<Menu> menus);
    void run_menu(void* window, const std::vector<MenuItem>& items, const Vector2& at);
} // namespace star::platform::macos
