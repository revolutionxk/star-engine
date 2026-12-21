#pragma once

#include <span>
#include <vector>

#include "star/core/types.hpp"

namespace star::resources {
    [[nodiscard]] std::vector<u8> build_mip_chain(std::span<const u8> rgba, u32 width, u32 height, bool srgb);
} // namespace star::resources
