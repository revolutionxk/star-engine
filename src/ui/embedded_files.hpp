#pragma once

#include <span>
#include <string_view>

#include "star/core/types.hpp"

namespace star::ui {
    [[nodiscard]] std::span<const u8> embedded_file(std::string_view name);
} // namespace star::ui
