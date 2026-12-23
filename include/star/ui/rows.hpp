#pragma once

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "star/ui/model.hpp"

namespace star::ui {
    template<typename Row>
    class Rows {
      public:
        void show_in(Model& model, const std::string& name) {
            model.show(name, m_visible);
            model.show(name + "_count", m_count);
            model.show(name + "_first", m_first);
            model.show(name + "_target", m_target);
            model.on(name + "_scrolled", [this](const int first, const int visible) {
                m_first = first;
                m_window = visible;
                cut();
            });
        }

        void set(std::vector<Row> rows) {
            if (rows == m_rows)
                return;
            m_rows = std::move(rows);
            set(m_rows.size(), [this](const std::size_t index) { return m_rows[index]; });
        }

        void set(const std::size_t count, std::function<Row(std::size_t)> row_at) {
            m_count = static_cast<int>(count);
            m_row_at = std::move(row_at);
            cut();
        }

        void scroll_to(const int index) {
            m_target = -1;
            m_target = index;
        }

        [[nodiscard]] int first() const {
            return *m_first;
        }

        [[nodiscard]] int window() const noexcept {
            return m_window;
        }

        [[nodiscard]] const std::vector<Row>& all() const noexcept {
            return m_rows;
        }

      private:
        void cut() {
            const auto count = static_cast<std::size_t>(*m_count);
            const auto first = std::min(static_cast<std::size_t>(std::max(*m_first, 0)), count);
            const auto last = std::min(first + static_cast<std::size_t>(std::max(m_window, 0)), count);
            std::vector<Row> visible;
            for (auto index = first; index < last; ++index)
                visible.push_back(m_row_at(index));
            m_visible = std::move(visible);
        }

        std::vector<Row> m_rows;
        std::function<Row(std::size_t)> m_row_at;
        Value<std::vector<Row>> m_visible;
        Value<int> m_count{0};
        Value<int> m_first{0};
        Value<int> m_target{-1};
        int m_window{0};
    };
} // namespace star::ui
