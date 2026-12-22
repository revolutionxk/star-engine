#pragma once

#include <algorithm>
#include <cstring>

#include "star/core/types.hpp"

namespace star {
    class Hasher {
      public:
        void add(const void* data, const std::size_t size) noexcept {
            const auto* bytes = static_cast<const u8*>(data);
            for (std::size_t i = 0; i < size; i += sizeof(u64)) {
                u64 word = 0;
                std::memcpy(&word, bytes + i, std::min(sizeof(word), size - i));
                m_value = (m_value ^ word) * 0x9e3779b97f4a7c15ull;
                m_value ^= m_value >> 29;
            }
        }

        template<typename T>
        void add(const T& value) noexcept {
            add(&value, sizeof(T));
        }

        [[nodiscard]] u64 value() const noexcept {
            return m_value;
        }

      private:
        u64 m_value{0xcbf29ce484222325ull};
    };
} // namespace star
