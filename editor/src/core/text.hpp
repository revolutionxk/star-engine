#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace star::editor {
    [[nodiscard]] inline std::string lowercase(std::string text) {
        std::ranges::transform(text, text.begin(),
                               [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    [[nodiscard]] inline bool contains_ignoring_case(const std::string_view text, const std::string_view part) {
        return !std::ranges::search(text, part, [](const unsigned char a, const unsigned char b) {
                    return std::tolower(a) == std::tolower(b);
                }).empty();
    }

    [[nodiscard]] inline int match_score(const std::string_view label, const std::string_view query) {
        const auto text = lowercase(std::string{label});
        const auto wanted = lowercase(std::string{query});
        const auto place = text.find(wanted);
        if (place == 0)
            return 3;
        if (place != std::string::npos)
            return text[place - 1] == ' ' ? 2 : 1;

        std::size_t matched = 0;
        for (const char c : text)
            if (matched < wanted.size() && c == wanted[matched])
                ++matched;
        return matched == wanted.size() && wanted.size() > 1 ? 0 : -1;
    }
} // namespace star::editor
