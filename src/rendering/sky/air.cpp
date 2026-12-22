#include "star/rendering/sky/air.hpp"

#include <algorithm>
#include <cmath>

namespace star::rendering {
    namespace detail {
        constexpr f32 PLANET_RADIUS = 6360.0f;
        constexpr f32 AIR_THICKNESS = 100.0f;
        constexpr f32 SUN_RADIUS_SIN = 0.0047f;
        constexpr f32 HAZE_PER_TURBIDITY = 0.012f;
        constexpr f32 HAZE_ALBEDO = 0.9f;
        constexpr u32 STEPS = 48;
    } // namespace detail

    Air Air::with_turbidity(const f32 turbidity) {
        Air air;
        air.haze_extinction = detail::HAZE_PER_TURBIDITY * std::max(turbidity - 1.0f, 0.0f);
        air.haze_scattering = air.haze_extinction * detail::HAZE_ALBEDO;
        return air;
    }

    Vector3 Air::light_reaching_ground(const f32 light_elevation_sin) const {
        const f32 visible = math::smoothstep(-detail::SUN_RADIUS_SIN, detail::SUN_RADIUS_SIN, light_elevation_sin);
        if (visible <= 0.0f)
            return {};

        const f32 rise = detail::PLANET_RADIUS * std::max(light_elevation_sin, 0.0f);
        const f32 chord = detail::AIR_THICKNESS * (2.0f * detail::PLANET_RADIUS + detail::AIR_THICKNESS);
        const f32 length = std::sqrt(rise * rise + chord) - rise;

        f32 rayleigh = 0.0f;
        f32 haze = 0.0f;
        f32 ozone = 0.0f;
        f32 previous = 0.0f;
        for (u32 i = 1; i <= detail::STEPS; ++i) {
            const f32 ratio = static_cast<f32>(i) / static_cast<f32>(detail::STEPS);
            const f32 next = length * ratio * ratio;
            const f32 step = next - previous;
            const f32 t = previous + step * 0.5f;
            previous = next;

            const f32 squared = t * t + 2.0f * rise * t;
            const f32 height =
                squared / (std::sqrt(squared + detail::PLANET_RADIUS * detail::PLANET_RADIUS) + detail::PLANET_RADIUS);
            rayleigh += std::exp(-height / rayleigh_height) * step;
            haze += std::exp(-height / haze_height) * step;
            ozone += std::max(1.0f - std::abs(height - 25.0f) / 15.0f, 0.0f) * step;
        }

        const auto through = [&](const f32 scattering, const f32 absorption) {
            return visible * std::exp(-(scattering * rayleigh + haze_extinction * haze + absorption * ozone));
        };
        return {through(rayleigh_scattering.x, ozone_absorption.x), through(rayleigh_scattering.y, ozone_absorption.y),
                through(rayleigh_scattering.z, ozone_absorption.z)};
    }
} // namespace star::rendering
