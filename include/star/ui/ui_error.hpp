#pragma once

#include <string_view>

#include "star/core/result.hpp"
#include "star/core/types.hpp"

namespace star::ui {
    enum class UiError : u8 {
        NotFound,
        Malformed
    };

    [[nodiscard]] std::string_view describe(UiError error);
} // namespace star::ui
