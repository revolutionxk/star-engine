#pragma once

#include <algorithm>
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
            m_count = static_cast<int>(m_rows.size());
            cut();
        }

        void scroll_to(const int index) {
            m_target = -1;
            m_target = index;
        }

        [[nodiscard]] const std::vector<Row>& all() const noexcept {
            return m_rows;
        }

      private:
        void cut() {
            const auto count = m_rows.size();
            const auto first = std::min(static_cast<std::size_t>(std::max(*m_first, 0)), count);
            const auto last = std::min(first + static_cast<std::size_t>(std::max(m_window, 0)), count);
            m_visible = std::vector<Row>(m_rows.begin() + static_cast<std::ptrdiff_t>(first),
                                         m_rows.begin() + static_cast<std::ptrdiff_t>(last));
        }

        std::vector<Row> m_rows;
        Value<std::vector<Row>> m_visible;
        Value<int> m_count{0};
        Value<int> m_first{0};
        Value<int> m_target{-1};
        int m_window{0};
    };
} // namespace star::ui
