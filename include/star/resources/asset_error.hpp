#pragma once

#include <string_view>

#include "star/core/result.hpp"
#include "star/core/types.hpp"

namespace star::resources {
    enum class AssetError : u8 {
        NotFound,
        Malformed,
        Unsupported,
        UploadFailed,
        WriteFailed
    };

    [[nodiscard]] std::string_view describe(AssetError error);
} // namespace star::resources
