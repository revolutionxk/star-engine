#pragma once

#include <cstddef>
#include <functional>
#include <limits>

#include "star/core/types.hpp"

namespace star {
    template<typename>
    struct Handle {
        static constexpr u32 INVALID_ID = std::numeric_limits<u32>::max();

        u32 id{INVALID_ID};
        u32 generation{0};

        [[nodiscard]] constexpr bool is_valid() const noexcept {
            return id != INVALID_ID;
        }

        constexpr void reset() noexcept {
            *this = {};
        }

        constexpr bool operator==(const Handle&) const noexcept = default;
    };
} // namespace star

template<typename T>
struct std::hash<star::Handle<T>> {
    std::size_t operator()(const star::Handle<T>& handle) const noexcept {
        return std::hash<star::u64>{}(static_cast<star::u64>(handle.id) << 32 | handle.generation);
    }
};
