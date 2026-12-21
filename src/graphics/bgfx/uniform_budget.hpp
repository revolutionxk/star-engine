#pragma once

#include <unordered_map>
#include <utility>
#include <vector>

#include "star/core/types.hpp"

namespace star::graphics {
    [[nodiscard]] inline u32 uniform_block_size(const std::vector<u8>& bytecode) noexcept {
        if (bytecode.size() < 2)
            return 0;
        return static_cast<u32>(bytecode[bytecode.size() - 2]) | static_cast<u32>(bytecode.back()) << 8;
    }

    class UniformBudget {
      public:
        explicit UniformBudget(const u64 capacity) : m_capacity(capacity) {}

        void set_cost(const u32 program, const u32 bytes) {
            m_costs[program] = bytes;
        }

        [[nodiscard]] bool has_room_for(const u32 program) {
            if (m_used + cost(program) <= m_capacity)
                return true;
            ++m_rejected;
            return false;
        }

        void spend(const u32 program) {
            m_used += cost(program);
        }

        u32 next_frame() noexcept {
            m_used = 0;
            return std::exchange(m_rejected, 0u);
        }

      private:
        [[nodiscard]] u32 cost(const u32 program) const {
            const auto it = m_costs.find(program);
            return it != m_costs.end() ? it->second : 0;
        }

        std::unordered_map<u32, u32> m_costs;
        u64 m_capacity;
        u64 m_used{0};
        u32 m_rejected{0};
    };
} // namespace star::graphics
