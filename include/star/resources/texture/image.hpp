#pragma once

#include <span>

#include "star/resources/asset_error.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    [[nodiscard]] Result<RawTexture, AssetError> decode_image(std::span<const u8> bytes, TextureUse use);
} // namespace star::resources
