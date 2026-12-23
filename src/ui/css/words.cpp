#include "words.hpp"

#include <algorithm>
#include <cctype>

namespace star::ui {
    static bool is_space(const char letter) {
        return std::isspace(static_cast<unsigned char>(letter)) != 0;
    }

    static std::vector<std::string> cut(const std::string_view text, const auto& is_separator) {
        std::vector<std::string> parts;
        std::string part;
        int depth = 0;
        char quote = '\0';
        const auto finish = [&] {
            if (auto word = trimmed(part); !word.empty())
                parts.push_back(std::move(word));
            part.clear();
        };
        for (const char letter : text) {
            if (quote != '\0')
                quote = letter == quote ? '\0' : quote;
            else if (letter == '"' || letter == '\'')
                quote = letter;
            else if (letter == '(' || letter == '[')
                ++depth;
            else if (letter == ')' || letter == ']')
                --depth;
            else if (depth == 0 && is_separator(letter)) {
                finish();
                continue;
            }
            part += letter;
        }
        finish();
        return parts;
    }

    std::string trimmed(const std::string_view text) {
        const auto first = std::ranges::find_if_not(text, is_space);
        const auto last = std::find_if_not(text.rbegin(), text.rend(), is_space).base();
        return first < last ? std::string{first, last} : std::string{};
    }

    std::string lowered(const std::string_view text) {
        std::string result{text};
        std::ranges::transform(result, result.begin(),
                               [](const unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
        return result;
    }

    std::string replaced(const std::string_view text, const std::string_view from, const std::string_view to) {
        std::string result{text};
        for (auto at = result.find(from); at != std::string::npos; at = result.find(from, at + to.size()))
            result.replace(at, from.size(), to);
        return result;
    }

    std::string joined(const std::vector<std::string>& parts, const std::string_view between) {
        std::string result;
        for (const auto& part : parts) {
            if (!result.empty())
                result += between;
            result += part;
        }
        return result;
    }

    std::vector<std::string> split(const std::string_view text, const char separator) {
        return cut(text, [separator](const char letter) { return letter == separator; });
    }

    std::vector<std::string> words_of(const std::string_view text) {
        return cut(text, is_space);
    }
} // namespace star::ui
