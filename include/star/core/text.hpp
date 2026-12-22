#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace star {
    [[nodiscard]] inline std::string lowercase(std::string text) {
        std::ranges::transform(text, text.begin(),
                               [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    [[nodiscard]] inline bool contains_ignoring_case(const std::string_view text, const std::string_view part) {
        const auto found = std::ranges::search(text, part, [](const unsigned char a, const unsigned char b) {
            return std::tolower(a) == std::tolower(b);
        });
        return part.empty() || !found.empty();
    }
} // namespace star
