#pragma once

#include <array>

#include "star/core/types.hpp"

namespace star::resources::detail {
    constexpr std::array<char, 8> PACK_MAGIC{'S', 'T', 'A', 'R', 'P', 'A', 'K', '\0'};
    constexpr u32 PACK_VERSION = 1;

    struct PackHeader {
        std::array<char, 8> magic{PACK_MAGIC};
        u32 version{PACK_VERSION};
        u32 reserved{0};
        u64 table_offset{0};
        u64 table_stored_size{0};
        u64 table_size{0};
    };

    static_assert(sizeof(PackHeader) == 40);
} // namespace star::resources::detail
