#pragma once

#include <bit>
#include <cstring>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

#include "star/core/types.hpp"

namespace star::resources::detail {
    static_assert(std::endian::native == std::endian::little);

    class ByteWriter {
      public:
        template<typename T>
            requires std::is_trivially_copyable_v<T>
        void write(const T& value) {
            append(&value, sizeof(T));
        }

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        void write_array(const std::vector<T>& values) {
            append(values.data(), values.size() * sizeof(T));
        }

        void write_string(const std::string& text) {
            write(static_cast<u32>(text.size()));
            append(text.data(), text.size());
        }

        [[nodiscard]] std::vector<u8> take() {
            return std::move(m_bytes);
        }

      private:
        void append(const void* data, const std::size_t size) {
            const auto* first = static_cast<const u8*>(data);
            m_bytes.insert(m_bytes.end(), first, first + size);
        }

        std::vector<u8> m_bytes;
    };

    class ByteReader {
      public:
        explicit ByteReader(const std::span<const u8> bytes) : m_bytes(bytes) {}

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] bool read(T& value) {
            return copy(&value, sizeof(T));
        }

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] bool read_array(std::vector<T>& values, const u64 count) {
            if (count > m_bytes.size() / sizeof(T))
                return false;
            values.resize(count);
            return copy(values.data(), count * sizeof(T));
        }

        [[nodiscard]] bool read_string(std::string& text) {
            u32 size = 0;
            if (!read(size) || size > m_bytes.size())
                return false;
            text.resize(size);
            return copy(text.data(), size);
        }

        [[nodiscard]] bool at_end() const noexcept {
            return m_bytes.empty();
        }

      private:
        bool copy(void* target, const std::size_t size) {
            if (size > m_bytes.size())
                return false;
            if (size > 0)
                std::memcpy(target, m_bytes.data(), size);
            m_bytes = m_bytes.subspan(size);
            return true;
        }

        std::span<const u8> m_bytes;
    };
} // namespace star::resources::detail
