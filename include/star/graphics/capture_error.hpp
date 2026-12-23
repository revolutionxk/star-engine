#pragma once

#include <string_view>

#include "star/core/result.hpp"
#include "star/core/types.hpp"

namespace star::graphics {
    enum class CaptureError : u8 {
        NoTool,
        AlreadyCapturing,
        Refused
    };

    [[nodiscard]] std::string_view describe(CaptureError error);
} // namespace star::graphics
