#include "style_language.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <iterator>
#include <utility>

#include "star/core/logger.hpp"
#include "words.hpp"

namespace star::ui {
    constexpr int DEEPEST_CALL = 64;

    static bool is_name(const char letter) {
        return std::isalnum(static_cast<unsigned char>(letter)) || letter == '-' || letter == '_';
    }

    static std::string_view name_at(const std::string_view text, const std::size_t start) {
        std::size_t end = start;
        while (end < text.size() && is_name(text[end]))
            ++end;
        return text.substr(start, end - start);
    }

    static bool takes_raw_blocks(const std::string_view head) {
        constexpr std::array raw{"@keyframes", "@spritesheet", "@font-face", "@decorator"};
        return std::ranges::any_of(raw, [head](const std::string_view rule) { return head.starts_with(rule); });
    }

    const std::string* StyleLanguage::Scope::find(const std::string_view name) const {
        const auto it = variables.find(name);
        return it != variables.end() ? &it->second : outer ? outer->find(name) : nullptr;
    }

    void StyleLanguage::Reader::advance() {
        if (m_text.source[m_at] == '\n')
            ++m_line;
        ++m_at;
    }

    bool StyleLanguage::Reader::skip_comment() {
        const std::string_view rest = std::string_view{m_text.source}.substr(m_at);
        const char before = m_at > 0 ? m_text.source[m_at - 1] : '\n';
        const bool is_line = rest.starts_with("//") && std::string_view{" \t\r\n;{},"}.contains(before);
        if (!is_line && !rest.starts_with("/*"))
            return false;
        const auto end = is_line ? rest.find('\n') : rest.find("*/", 2);
        const auto length = end == std::string_view::npos ? rest.size() : end + (is_line ? 0 : 2);
        for (std::size_t i = 0; i < length; ++i)
            advance();
        return true;
    }

    StyleLanguage::Statement StyleLanguage::Reader::next() {
        const auto& source = m_text.source;
        Statement statement;
        int depth = 0;
        char quote = '\0';
        while (m_at < source.size()) {
            const char letter = source[m_at];
            if (quote == '\0' && skip_comment())
                continue;
            if (statement.head.empty()) {
                if (std::isspace(static_cast<unsigned char>(letter))) {
                    advance();
                    continue;
                }
                statement.line = m_line;
            }
            if (quote != '\0') {
                quote = letter == quote ? '\0' : quote;
            } else if (letter == '"' || letter == '\'') {
                quote = letter;
            } else if (letter == '(' || letter == '[' || (letter == '{' && statement.head.ends_with('#'))) {
                ++depth;
            } else if (depth > 0) {
                depth -= letter == ')' || letter == ']' || letter == '}' ? 1 : 0;
            } else if (letter == ';' || letter == '{' || letter == '}') {
                advance();
                statement.end = letter;
                statement.head = trimmed(statement.head);
                return statement;
            }
            statement.head += letter;
            advance();
        }
        statement.head = trimmed(statement.head);
        return statement;
    }

    StyleLanguage::Text StyleLanguage::Reader::block() {
        Text inside{{}, m_text.path, m_line};
        int depth = 1;
        char quote = '\0';
        while (m_at < m_text.source.size()) {
            const int line = m_line;
            if (quote == '\0' && skip_comment()) {
                inside.source.append(static_cast<std::size_t>(m_line - line), '\n');
                continue;
            }
            const char letter = m_text.source[m_at];
            if (quote != '\0')
                quote = letter == quote ? '\0' : quote;
            else if (letter == '"' || letter == '\'')
                quote = letter;
            else if (letter == '{')
                ++depth;
            else if (letter == '}' && --depth == 0)
                break;
            inside.source += letter;
            advance();
        }
        if (m_at < m_text.source.size())
            advance();
        return inside;
    }

    std::string StyleLanguage::translate(const std::string_view source, const std::string& path) {
        m_mixins.clear();
        m_open_files.assign(1, path);
        m_written.clear();
        m_media.clear();
        m_selector.clear();
        m_line = 1;
        m_depth = 0;
        Scope scope;
        run({std::string{source}, path}, {}, scope);
        enter({}, {});
        return std::exchange(m_written, {});
    }

    void StyleLanguage::run(const Text& text, const Place& place, Scope& scope) {
        Reader reader{text};
        while (true) {
            const auto statement = reader.next();
            if (statement.end == '{')
                run_block(statement, reader, place, scope);
            else if (!statement.head.empty())
                run_line(statement, reader, place, scope);
            else if (statement.end == '\0')
                return;
        }
    }

    void StyleLanguage::run_block(const Statement& statement, Reader& reader, const Place& place, Scope& scope) {
        const auto& head = statement.head;
        if (head.starts_with("@mixin")) {
            define_mixin(statement, reader);
            return;
        }
        const auto body = reader.block();
        if (head.starts_with("@include")) {
            const Content content{body, &scope, place.content};
            include(head.substr(8), &content, reader, statement.line, place, scope);
            return;
        }
        const auto name = filled(head, scope, reader, statement.line);
        if (takes_raw_blocks(name)) {
            write_raw(place, name, filled(body.source, scope, reader, body.line), statement.line);
            return;
        }

        auto inner = place;
        if (name.starts_with("@media")) {
            const auto query = trimmed(std::string_view{name}.substr(6));
            inner.media = place.media.empty() ? query : place.media + " and " + query;
        } else if (name.starts_with('@')) {
            STAR_LOG_WARN(LogCategory::Ui, "{}:{}: '{}' is not understood", reader.path(), statement.line, name);
            return;
        } else {
            inner.selectors.clear();
            std::vector<std::string> wanted;
            for (const auto& selector : split(name, ','))
                std::ranges::copy(spread(selector), std::back_inserter(wanted));
            for (const auto& outer : place.selectors.empty() ? std::vector<std::string>{""} : place.selectors)
                for (const auto& selector : wanted) {
                    if (selector.contains('&'))
                        inner.selectors.push_back(replaced(selector, "&", outer));
                    else
                        inner.selectors.push_back(outer.empty() ? selector : outer + " " + selector);
                }
        }
        Scope local{&scope, {}};
        run(body, inner, local);
    }

    void StyleLanguage::run_line(const Statement& statement, const Reader& reader, const Place& place, Scope& scope) {
        const std::string_view head = statement.head;
        if (head.starts_with("@import")) {
            import(filled(head.substr(7), scope, reader, statement.line), reader, statement.line, place, scope);
            return;
        }
        if (head.starts_with("@include")) {
            include(std::string{head.substr(8)}, nullptr, reader, statement.line, place, scope);
            return;
        }
        if (head.starts_with("@content")) {
            if (const auto* content = place.content) {
                auto inner = place;
                inner.content = content->outer;
                Scope local{content->scope, {}};
                run(content->body, inner, local);
            }
            return;
        }
        const auto colon = head.find(':');
        if (colon == std::string_view::npos || head.starts_with('@')) {
            STAR_LOG_WARN(LogCategory::Ui, "{}:{}: '{}' is not understood", reader.path(), statement.line, head);
            return;
        }
        auto value = filled(trimmed(head.substr(colon + 1)), scope, reader, statement.line);
        if (!head.starts_with('$')) {
            const auto name = filled(trimmed(head.substr(0, colon)), scope, reader, statement.line);
            write(place, name + ": " + value + ";", statement.line);
            return;
        }
        const auto name = trimmed(head.substr(1, colon - 1));
        constexpr std::string_view fallback = "!default";
        if (value.ends_with(fallback)) {
            if (scope.find(name))
                return;
            value = trimmed(std::string_view{value}.substr(0, value.size() - fallback.size()));
        }
        scope.variables.insert_or_assign(name, value);
    }

    void StyleLanguage::define_mixin(const Statement& statement, Reader& reader) {
        const std::string head = trimmed(std::string_view{statement.head}.substr(6));
        const std::string name{name_at(head, 0)};
        Mixin mixin;
        if (const auto open = head.find('('); open != std::string::npos)
            for (const auto& parameter :
                 split(std::string_view{head}.substr(open + 1, head.rfind(')') - open - 1), ',')) {
                const auto colon = parameter.find(':');
                mixin.parameters.emplace_back(
                    trimmed(std::string_view{parameter}.substr(1, colon == std::string::npos ? colon : colon - 1)),
                    colon == std::string::npos ? "" : trimmed(std::string_view{parameter}.substr(colon + 1)));
            }
        mixin.body = reader.block();
        m_mixins.insert_or_assign(name, std::move(mixin));
    }

    void StyleLanguage::include(const std::string& call, const Content* content, const Reader& reader, const int line,
                                const Place& place, const Scope& scope) {
        const auto wanted = trimmed(call);
        const auto name = name_at(wanted, 0);
        const auto it = m_mixins.find(name);
        if (it == m_mixins.end() || m_depth >= DEEPEST_CALL) {
            STAR_LOG_WARN(LogCategory::Ui, "{}:{}: there is no mixin '{}'", reader.path(), line, name);
            return;
        }

        const auto mixin = it->second;
        Scope local{&scope, {}};
        for (const auto& [parameter, value] : mixin.parameters)
            local.variables.insert_or_assign(parameter, filled(value, local, reader, line));
        if (const auto open = wanted.find('('); open != std::string::npos) {
            std::size_t position = 0;
            for (const auto& argument :
                 split(std::string_view{wanted}.substr(open + 1, wanted.rfind(')') - open - 1), ',')) {
                const auto colon = argument.starts_with('$') ? argument.find(':') : std::string::npos;
                const auto value =
                    colon == std::string::npos ? argument : trimmed(std::string_view{argument}.substr(colon + 1));
                if (colon != std::string::npos)
                    local.variables.insert_or_assign(trimmed(std::string_view{argument}.substr(1, colon - 1)),
                                                     filled(value, scope, reader, line));
                else if (position < mixin.parameters.size())
                    local.variables.insert_or_assign(mixin.parameters[position++].first,
                                                     filled(value, scope, reader, line));
            }
        }
        auto inner = place;
        inner.content = content;
        ++m_depth;
        run(mixin.body, inner, local);
        --m_depth;
    }

    void StyleLanguage::import(const std::string& names, const Reader& reader, const int line, const Place& place,
                               Scope& scope) {
        for (auto name : split(names, ',')) {
            if (name.starts_with("url("))
                name = name.substr(4, name.size() - 5);
            std::erase_if(name, [](const char letter) { return letter == '"' || letter == '\''; });
            const std::filesystem::path wanted{name};
            const auto folder =
                name.starts_with('/') ? std::filesystem::path{} : std::filesystem::path{reader.path()}.parent_path();
            const auto base = (folder / wanted.relative_path()).lexically_normal();
            const auto partial = base.parent_path() / ("_" + base.filename().generic_string());

            std::optional<std::string> source;
            std::string path;
            for (const auto& candidate : {base, partial})
                for (const auto* extension : {"", ".scss", ".rcss", ".css"})
                    if (!source) {
                        path = candidate.generic_string() + extension;
                        source = m_load(path);
                    }
            if (!source) {
                STAR_LOG_WARN(LogCategory::Ui, "{}:{}: the style '{}' was not found", reader.path(), line, name);
                continue;
            }
            if (std::ranges::contains(m_open_files, path))
                continue;
            m_open_files.push_back(path);
            run({*source, path}, place, scope);
            m_open_files.pop_back();
        }
    }

    std::vector<std::string> StyleLanguage::spread(const std::string& selector) {
        const auto start = std::min(selector.find(":is("), selector.find(":where("));
        if (start == std::string::npos)
            return {selector};
        const auto open = selector.find('(', start) + 1;
        auto end = open;
        for (int depth = 1; end < selector.size() && depth > 0; ++end)
            depth += selector[end] == '(' ? 1 : selector[end] == ')' ? -1 : 0;
        std::vector<std::string> selectors;
        for (const auto& option : split(selector.substr(open, end - open - 1), ','))
            std::ranges::copy(spread(selector.substr(0, start) + option + selector.substr(end)),
                              std::back_inserter(selectors));
        return selectors;
    }

    std::string StyleLanguage::filled(const std::string_view text, const Scope& scope, const Reader& reader,
                                      const int line) const {
        std::string result;
        for (std::size_t at = 0; at < text.size();) {
            if (text.substr(at).starts_with("#{")) {
                const auto end = text.find('}', at);
                result += filled(text.substr(at + 2, end - at - 2), scope, reader, line);
                at = end == std::string_view::npos ? text.size() : end + 1;
                continue;
            }
            const auto name = text[at] == '$' ? name_at(text, at + 1) : std::string_view{};
            if (name.empty()) {
                result += text[at++];
                continue;
            }
            if (const auto* value = scope.find(name))
                result += *value;
            else
                STAR_LOG_WARN(LogCategory::Ui, "{}:{}: the variable '${}' has no value", reader.path(), line, name);
            at += name.size() + 1;
        }
        return result;
    }

    void StyleLanguage::write(const Place& place, const std::string& declaration, const int line) {
        if (place.selectors.empty()) {
            STAR_LOG_WARN(LogCategory::Ui, "{}:{}: '{}' is outside of a rule", m_open_files.back(), line, declaration);
            return;
        }
        enter(place.media, joined(place.selectors, ", "));
        reach(line);
        m_written += " " + declaration;
    }

    void StyleLanguage::write_raw(const Place& place, const std::string& head, const std::string& body,
                                  const int line) {
        enter(place.media, {});
        reach(line);
        m_written += " " + head + " {" + body + "}";
        m_line += static_cast<int>(std::ranges::count(body, '\n'));
    }

    void StyleLanguage::reach(const int line) {
        while (m_line < line) {
            m_written += '\n';
            ++m_line;
        }
    }

    void StyleLanguage::enter(const std::string& media, const std::string& selector) {
        if (m_media == media && m_selector == selector)
            return;
        if (!m_selector.empty())
            m_written += " }";
        if (m_media != media) {
            if (!m_media.empty())
                m_written += " }";
            if (!media.empty())
                m_written += " @media " + media + " {";
        }
        if (!selector.empty())
            m_written += " " + selector + " {";
        m_media = media;
        m_selector = selector;
    }
} // namespace star::ui
