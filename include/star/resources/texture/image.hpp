#pragma once

#include <optional>
#include <span>

#include "star/resources/raw_assets.hpp"

namespace star::resources {
    [[nodiscard]] std::optional<RawTexture> decode_image(std::span<const u8> bytes, TextureUse use);
} // namespace star::resources
