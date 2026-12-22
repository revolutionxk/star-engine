#include "color.hpp"

#include <algorithm>
#include <cmath>

namespace star::editor {
    Vector3 hsv_of(const Vector3& rgb) {
        const f32 value = std::max({rgb.x, rgb.y, rgb.z});
        const f32 spread = value - std::min({rgb.x, rgb.y, rgb.z});
        if (spread <= 0.0f)
            return {0.0f, 0.0f, value};

        f32 hue = 0.0f;
        if (value == rgb.x)
            hue = (rgb.y - rgb.z) / spread;
        else if (value == rgb.y)
            hue = 2.0f + (rgb.z - rgb.x) / spread;
        else
            hue = 4.0f + (rgb.x - rgb.y) / spread;
        hue /= 6.0f;
        return {hue < 0.0f ? hue + 1.0f : hue, spread / value, value};
    }

    Vector3 rgb_of(const Vector3& hsv) {
        const auto channel = [&hsv](const f32 shift) {
            const f32 position = std::fmod(shift + hsv.x * 6.0f, 6.0f);
            return hsv.z - hsv.z * hsv.y * std::clamp(std::min(position, 4.0f - position), 0.0f, 1.0f);
        };
        return {channel(5.0f), channel(3.0f), channel(1.0f)};
    }

    Vector3 color_of_temperature(const f32 kelvin) {
        const f32 t = kelvin / 100.0f;
        const auto unit = [](const f32 value) { return std::clamp(value / 255.0f, 0.0f, 1.0f); };
        const f32 red = t <= 66.0f ? 255.0f : 329.698727f * std::pow(t - 60.0f, -0.1332047592f);
        const f32 green =
            t <= 66.0f ? 99.4708026f * std::log(t) - 161.1195682f : 288.1221695f * std::pow(t - 60.0f, -0.0755148492f);
        const f32 blue = t >= 66.0f ? 255.0f : t <= 19.0f ? 0.0f : 138.5177312f * std::log(t - 10.0f) - 305.0447927f;
        return {unit(red), unit(green), unit(blue)};
    }
} // namespace star::editor
