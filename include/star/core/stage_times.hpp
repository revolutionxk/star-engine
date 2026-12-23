#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <utility>

#include "star/core/types.hpp"

namespace star {
    enum class Stage : u8 {
        Physics,
        Scripts,
        Animation,
        Sound,
        Gathering,
        Interface,
        Drawing,
        Count
    };

    class StageTimes {
      public:
        using Milliseconds = std::array<f64, static_cast<std::size_t>(Stage::Count)>;

        void measure(const Stage stage, auto&& work) {
            const auto start = std::chrono::steady_clock::now();
            work();
            const std::chrono::duration<f64, std::milli> spent = std::chrono::steady_clock::now() - start;
            m_spent[static_cast<std::size_t>(stage)] += spent.count();
        }

        [[nodiscard]] Milliseconds take() noexcept {
            return std::exchange(m_spent, {});
        }

      private:
        Milliseconds m_spent{};
    };
} // namespace star
