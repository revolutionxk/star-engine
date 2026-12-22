#include "log_text.hpp"

#include <cctype>

#include <RmlUi/Core/StringUtilities.h>
#include <spdlog/fmt/fmt.h>

namespace star::editor {
    static bool is_digit(const std::string_view text, const std::size_t at) {
        return at < text.size() && std::isdigit(static_cast<unsigned char>(text[at]));
    }

    static bool is_word(const std::string_view text, const std::size_t at) {
        return at < text.size() && (std::isalnum(static_cast<unsigned char>(text[at])) || text[at] == '_');
    }

    static std::size_t end_of_name(const std::string_view text, const std::size_t start) {
        const char quote = text[start];
        if ((quote != '\'' && quote != '"') || (start > 0 && is_word(text, start - 1)))
            return start;
        auto end = text.find(quote, start + 1);
        while (end != std::string_view::npos && is_word(text, end + 1))
            end = text.find(quote, end + 1);
        return end != std::string_view::npos ? end + 1 : start;
    }

    static std::size_t end_of_number(const std::string_view text, const std::size_t start) {
        if (!is_digit(text, start) || (start > 0 && is_word(text, start - 1)))
            return start;
        auto end = start;
        while (is_word(text, end) || (end < text.size() && text[end] == '%') ||
               (end < text.size() && (text[end] == '.' || text[end] == ':') && is_digit(text, end + 1)))
            ++end;
        return end;
    }

    static std::string escaped(const std::string_view text) {
        std::string safe;
        for (const char c : text) {
            switch (c) {
                case '{':
                    safe += "&#123;";
                    break;
                case '}':
                    safe += "&#125;";
                    break;
                default:
                    safe += Rml::StringUtilities::EncodeRml(std::string{c});
            }
        }
        return safe;
    }

    std::string colored(const std::string_view message) {
        std::string rml;
        std::size_t plain = 0;
        for (std::size_t at = 0; at < message.size();) {
            const auto name_end = end_of_name(message, at);
            const auto end = name_end != at ? name_end : end_of_number(message, at);
            if (end == at) {
                ++at;
                continue;
            }
            auto start = at;
            while (start > plain && message[start - 1] == ' ')
                --start;
            rml += fmt::format(R"({}<span class="{}">{}</span>)", escaped(message.substr(plain, start - plain)),
                               name_end != at ? "name" : "number", escaped(message.substr(start, end - start)));
            plain = at = end;
        }
        return rml + escaped(message.substr(plain));
    }
} // namespace star::editor
