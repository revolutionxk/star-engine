#pragma once

#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"

namespace star::rendering {
    class Viewport;
    struct AtmosphereSnapshot;

    [[nodiscard]] f32 sky_view_height(const Viewport& viewport);

    class SkyUniforms {
      public:
        void resolve(graphics::DeviceContext& gpu);
        void upload(graphics::DeviceContext& gpu, const AtmosphereSnapshot& sky, f32 height) const;

      private:
        graphics::UniformId m_rayleigh;
        graphics::UniformId m_mie;
        graphics::UniformId m_ozone;
        graphics::UniformId m_ground;
        graphics::UniformId m_sun_direction;
        graphics::UniformId m_sun_light;
        graphics::UniformId m_moon_light;
        graphics::UniformId m_view;
    };
} // namespace star::rendering
