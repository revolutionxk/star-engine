#pragma once

#include <string>
#include <string_view>

namespace star::editor {
    [[nodiscard]] std::string colored(std::string_view message);
} // namespace star::editor
