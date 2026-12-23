#pragma once

#include <algorithm>
#include <optional>
#include <vector>

#include "star/core/types.hpp"

namespace star::rendering {
    class SlotPool {
      public:
        void reset(const u32 size) {
            m_free.assign(1, {0, size});
        }

        [[nodiscard]] std::optional<u32> take(const u32 count) {
            const auto span = std::ranges::find_if(m_free, [count](const Span& free) { return free.count >= count; });
            if (span == m_free.end())
                return std::nullopt;
            const u32 first = span->first;
            span->first += count;
            span->count -= count;
            if (span->count == 0)
                m_free.erase(span);
            return first;
        }

        void give_back(const u32 first, const u32 count) {
            if (count == 0)
                return;
            auto next = std::ranges::lower_bound(m_free, first, {}, &Span::first);
            next = m_free.insert(next, {first, count});
            if (const auto after = next + 1; after != m_free.end() && next->first + next->count == after->first) {
                next->count += after->count;
                m_free.erase(after);
            }
            if (next != m_free.begin())
                if (const auto before = next - 1; before->first + before->count == next->first) {
                    before->count += next->count;
                    m_free.erase(next);
                }
        }

      private:
        struct Span {
            u32 first{0};
            u32 count{0};
        };

        std::vector<Span> m_free;
    };
} // namespace star::rendering
