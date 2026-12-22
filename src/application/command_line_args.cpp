#include "star/application/command_line_args.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <string_view>

namespace star::application {
    namespace detail {
        bool is_option(const std::string_view token) {
            if (token.size() < 2 || token[0] != '-')
                return false;
            return token[1] != '.' && std::isdigit(static_cast<unsigned char>(token[1])) == 0;
        }
    } // namespace detail

    CommandLineArgs::CommandLineArgs(const int argc, const char* argv[]) {
        parse(argc, argv);
    }

    void CommandLineArgs::parse(const int argc, const char* argv[]) {
        *this = {};
        if (argc <= 0 || !argv)
            return;

        m_executable_path = argv[0];
        m_all.assign(argv + 1, argv + argc);
        for (std::size_t i = 0; i < m_all.size(); ++i) {
            const std::string& token = m_all[i];
            if (!detail::is_option(token)) {
                if (!token.empty())
                    m_positional.push_back(token);
                continue;
            }

            const std::string name = token.substr(std::min(token.find_first_not_of('-'), token.size()));
            if (const auto equals = name.find('='); equals != std::string::npos)
                m_values[name.substr(0, equals)] = name.substr(equals + 1);
            else if (i + 1 < m_all.size() && !detail::is_option(m_all[i + 1]))
                m_values[name] = m_all[++i];
            else
                m_flags.insert(name);
        }
    }

    const std::string* CommandLineArgs::find(const std::string& name) const {
        const auto it = m_values.find(name);
        return it != m_values.end() ? &it->second : nullptr;
    }

    bool CommandLineArgs::has_flag(const std::string& name) const {
        return m_flags.contains(name);
    }

    std::string CommandLineArgs::value(const std::string& name, const std::string& fallback) const {
        const auto* text = find(name);
        return text ? *text : fallback;
    }

    std::string CommandLineArgs::value(const std::string& name, const char* fallback) const {
        return value(name, std::string{fallback});
    }

    i32 CommandLineArgs::value(const std::string& name, const i32 fallback) const {
        const auto* text = find(name);
        if (!text)
            return fallback;
        i32 number = 0;
        const char* end = text->data() + text->size();
        const auto [parsed, error] = std::from_chars(text->data(), end, number);
        return error == std::errc{} && parsed == end ? number : fallback;
    }

    f32 CommandLineArgs::value(const std::string& name, const f32 fallback) const {
        const auto* text = find(name);
        if (!text || text->empty())
            return fallback;
        char* parsed = nullptr;
        const f32 number = std::strtof(text->c_str(), &parsed);
        return *parsed == '\0' ? number : fallback;
    }

    bool CommandLineArgs::value(const std::string& name, const bool fallback) const {
        if (has_flag(name))
            return true;
        const auto* text = find(name);
        if (!text)
            return fallback;

        std::string word = *text;
        std::ranges::transform(word, word.begin(), [](const unsigned char c) { return std::tolower(c); });
        constexpr std::array<std::string_view, 4> yes{"true", "1", "yes", "on"};
        constexpr std::array<std::string_view, 4> no{"false", "0", "no", "off"};
        if (std::ranges::contains(yes, word))
            return true;
        return std::ranges::contains(no, word) ? false : fallback;
    }
} // namespace star::application
