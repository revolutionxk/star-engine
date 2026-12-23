#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace star::ui {
    [[nodiscard]] std::string trimmed(std::string_view text);
    [[nodiscard]] std::string lowered(std::string_view text);
    [[nodiscard]] std::string replaced(std::string_view text, std::string_view from, std::string_view to);
    [[nodiscard]] std::string joined(const std::vector<std::string>& parts, std::string_view between);

    [[nodiscard]] std::vector<std::string> split(std::string_view text, char separator);
    [[nodiscard]] std::vector<std::string> words_of(std::string_view text);
} // namespace star::ui
