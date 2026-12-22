#pragma once

#include <string>
#include <string_view>

#include "star/core/text.hpp"

namespace star::editor {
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
