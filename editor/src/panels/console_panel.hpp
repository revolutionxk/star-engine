#pragma once

#include <memory>
#include <string>
#include <vector>

#include "../core/log_history.hpp"
#include "../ui/panel.hpp"
#include "star/ui/rows.hpp"

namespace star::editor {
    class Popups;

    class ConsolePanel final : public Panel {
      public:
        explicit ConsolePanel(Popups& popups);
        ~ConsolePanel() override;

        [[nodiscard]] std::string view() const override {
            return "console";
        }

        [[nodiscard]] int alerts() const override {
            return m_history.errors() - m_seen_errors;
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        struct Row {
            std::string time;
            std::string from;
            std::string topic;
            std::string text;
            std::string colored;
            std::string level;
            int times{1};

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("time", &Row::time);
                member("from", &Row::from);
                member("topic", &Row::topic);
                member("text", &Row::text);
                member("colored", &Row::colored);
                member("level", &Row::level);
                member("times", &Row::times);
            }
        };

        struct Filter {
            std::string label;
            std::string level;
            int count{0};
            bool is_on{true};

            bool operator==(const Filter&) const = default;

            static void describe(auto&& member) {
                member("label", &Filter::label);
                member("level", &Filter::level);
                member("count", &Filter::count);
                member("is_on", &Filter::is_on);
            }
        };

        [[nodiscard]] static Row row_of(const LogMessage& message);
        [[nodiscard]] std::string shown_text() const;
        void clear();
        void publish();
        void open_menu(const Vector2& at, const std::string& text);

        Popups& m_popups;
        LogHistory m_history;
        std::shared_ptr<spdlog::sinks::sink> m_sink;

        std::vector<std::shared_ptr<const LogMessage>> m_shown;
        ui::Rows<Row> m_rows;
        ui::Value<std::string> m_search;
        std::string m_searched;
        ui::Value<std::vector<Filter>> m_filters;
        int m_seen_errors{0};
        bool m_has_changed{true};
    };
} // namespace star::editor
