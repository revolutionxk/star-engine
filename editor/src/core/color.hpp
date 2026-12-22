#pragma once

#include "star/math/math.hpp"

namespace star::editor {
    [[nodiscard]] Vector3 hsv_of(const Vector3& rgb);
    [[nodiscard]] Vector3 rgb_of(const Vector3& hsv);
    [[nodiscard]] Vector3 color_of_temperature(f32 kelvin);
} // namespace star::editor
