#pragma once

#include "star/resources/raw_assets.hpp"

namespace star::resources {
    [[nodiscard]] RawTexture compressed(RawTexture texture, graphics::BlockFamily family);
} // namespace star::resources
