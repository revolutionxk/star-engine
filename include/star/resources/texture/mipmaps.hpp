#pragma once

#include <span>
#include <vector>

#include "star/core/types.hpp"

namespace star::resources {
    [[nodiscard]] u32 mip_count(u32 width, u32 height);
    [[nodiscard]] std::size_t mip_chain_size(u32 width, u32 height, std::size_t texel_size);

    [[nodiscard]] std::vector<u8> build_mip_chain(std::span<const u8> rgba, u32 width, u32 height, bool srgb);
} // namespace star::resources
