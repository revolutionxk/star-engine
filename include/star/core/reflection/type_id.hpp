#pragma once

#include <compare>
#include <functional>
#include <string_view>

#include "star/core/types.hpp"

namespace star::reflection {
    class TypeId {
      public:
        constexpr TypeId() = default;

        explicit constexpr TypeId(const std::string_view name) noexcept {
            m_value = 0xcbf29ce484222325ull;
            for (const char letter : name)
                m_value = (m_value ^ static_cast<u8>(letter)) * 0x100000001b3ull;
        }

        [[nodiscard]] static constexpr TypeId from_value(const u64 value) noexcept {
            TypeId id;
            id.m_value = value;
            return id;
        }

        [[nodiscard]] constexpr bool is_valid() const noexcept {
            return m_value != 0;
        }

        [[nodiscard]] constexpr u64 value() const noexcept {
            return m_value;
        }

        constexpr auto operator<=>(const TypeId&) const = default;

      private:
        u64 m_value{0};
    };
} // namespace star::reflection

template<>
struct std::hash<star::reflection::TypeId> {
    std::size_t operator()(const star::reflection::TypeId& id) const noexcept {
        return static_cast<std::size_t>(id.value());
    }
};
