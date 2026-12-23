#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace star::ui {
    class StyleLanguage {
      public:
        using Load = std::function<std::optional<std::string>(const std::string& path)>;

        explicit StyleLanguage(Load load) : m_load(std::move(load)) {}

        [[nodiscard]] std::string translate(std::string_view source, const std::string& path);

      private:
        struct Scope {
            const Scope* outer{nullptr};
            std::map<std::string, std::string, std::less<>> variables;

            [[nodiscard]] const std::string* find(std::string_view name) const;
        };

        struct Text {
            std::string source;
            std::string path;
            int line{1};
        };

        struct Statement {
            std::string head;
            char end{'\0'};
            int line{1};
        };

        class Reader {
          public:
            explicit Reader(const Text& text) : m_text(text), m_line(text.line) {}

            [[nodiscard]] Statement next();
            [[nodiscard]] Text block();

            [[nodiscard]] const std::string& path() const noexcept {
                return m_text.path;
            }

          private:
            bool skip_comment();
            void advance();

            const Text& m_text;
            std::size_t m_at{0};
            int m_line{1};
        };

        struct Mixin {
            std::vector<std::pair<std::string, std::string>> parameters;
            Text body;
        };

        struct Content {
            Text body;
            const Scope* scope{nullptr};
            const Content* outer{nullptr};
        };

        struct Place {
            std::vector<std::string> selectors;
            std::string media;
            const Content* content{nullptr};
        };

        void run(const Text& text, const Place& place, Scope& scope);
        void run_block(const Statement& statement, Reader& reader, const Place& place, Scope& scope);
        void run_line(const Statement& statement, const Reader& reader, const Place& place, Scope& scope);
        void define_mixin(const Statement& statement, Reader& reader);
        void include(const std::string& call, const Content* content, const Reader& reader, int line,
                     const Place& place, const Scope& scope);
        void import(const std::string& names, const Reader& reader, int line, const Place& place, Scope& scope);

        [[nodiscard]] static std::vector<std::string> spread(const std::string& selector);
        [[nodiscard]] std::string filled(std::string_view text, const Scope& scope, const Reader& reader,
                                         int line) const;

        void write(const Place& place, const std::string& declaration, int line);
        void write_raw(const Place& place, const std::string& head, const std::string& body, int line);
        void reach(int line);
        void enter(const std::string& media, const std::string& selector);

        Load m_load;
        std::map<std::string, Mixin, std::less<>> m_mixins;
        std::vector<std::string> m_open_files;
        std::string m_written;
        std::string m_media;
        std::string m_selector;
        int m_line{1};
        int m_depth{0};
    };
} // namespace star::ui
