#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../core/editor_log_sink.hpp"
#include "../ui/panel.hpp"
#include "star/ui/rows.hpp"

namespace star::editor {
    class ConsolePanel final : public Panel {
      public:
        ConsolePanel();
        ~ConsolePanel() override;

        [[nodiscard]] std::string view() const override {
            return "console";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        struct Row {
            std::string time;
            std::string from;
            std::string text;
            std::string level;

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("time", &Row::time);
                member("from", &Row::from);
                member("text", &Row::text);
                member("level", &Row::level);
            }
        };

        struct Filter {
            std::string label;
            std::string level;
            bool is_on{true};

            bool operator==(const Filter&) const = default;

            static void describe(auto&& member) {
                member("label", &Filter::label);
                member("is_on", &Filter::is_on);
            }
        };

        static constexpr std::size_t MAX_ROWS = 2000;

        [[nodiscard]] bool passes(const Row& row) const;

        std::shared_ptr<spdlog::sinks::sink> m_sink;
        std::mutex m_mutex;
        std::vector<Row> m_arrived;

        std::vector<Row> m_all;
        ui::Rows<Row> m_rows;
        ui::Value<std::string> m_search;
        ui::Value<std::vector<Filter>> m_filters;
    };
} // namespace star::editor
