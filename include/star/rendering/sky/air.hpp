#pragma once

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::rendering {
    struct Air {
        Vector3 rayleigh_scattering{0.005802f, 0.013558f, 0.0331f};
        f32 rayleigh_height{8.0f};
        f32 haze_scattering{0.0f};
        f32 haze_extinction{0.0f};
        f32 haze_height{1.2f};
        f32 haze_anisotropy{0.8f};
        Vector3 ozone_absorption{0.00065f, 0.001881f, 0.000085f};

        [[nodiscard]] static Air with_turbidity(f32 turbidity);

        [[nodiscard]] Vector3 light_reaching_ground(f32 light_elevation_sin) const;
    };
} // namespace star::rendering
