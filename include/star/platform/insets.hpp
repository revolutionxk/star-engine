#pragma once

#include "star/core/types.hpp"

namespace star::platform {
    struct Insets {
        f32 left{0.0f};
        f32 top{0.0f};
        f32 right{0.0f};
        f32 bottom{0.0f};

        [[nodiscard]] bool operator==(const Insets&) const = default;
    };
} // namespace star::platform
