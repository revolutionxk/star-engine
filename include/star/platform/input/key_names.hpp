#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "star/platform/input/input.hpp"

namespace star::platform {
    [[nodiscard]] const std::vector<KeyCode>& all_keys();
    [[nodiscard]] std::string name_of(KeyCode key);
    [[nodiscard]] KeyCode key_named(std::string_view name);
} // namespace star::platform
