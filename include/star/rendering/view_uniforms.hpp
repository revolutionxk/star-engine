#pragma once

#include <array>

#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/shadow_settings.hpp"

namespace star::rendering {
    struct ViewValues {
        Vector4 eye;
        Vector4 screen;
        Matrix4 view_proj_now;
        Matrix4 view_proj_before;
        Matrix4 world_to_view;
        Vector4 lens;

        Vector4 sun_direction;
        Vector4 sun_color;
        Vector4 light_grid;
        Vector4 view_style;

        std::array<Matrix4, MAX_SHADOW_CASCADES> cascades{};
        std::array<Vector4, MAX_SHADOW_CASCADES> cascade_tiles{};
        std::array<Vector4, MAX_SHADOW_CASCADES> cascade_spans{};
        Vector4 shadow_style;

        Vector4 ambient_sky;
        Vector4 ambient_ground;
        Vector4 environment;
    };

    class ViewUniforms {
      public:
        void upload(graphics::DeviceContext& gpu, u32 view_id, const ViewValues& values);

      private:
        void resolve(graphics::DeviceContext& gpu);

        graphics::UniformId m_eye;
        graphics::UniformId m_screen;
        graphics::UniformId m_view_proj_now;
        graphics::UniformId m_view_proj_before;
        graphics::UniformId m_world_to_view;
        graphics::UniformId m_lens;
        graphics::UniformId m_sun_direction;
        graphics::UniformId m_sun_color;
        graphics::UniformId m_light_grid;
        graphics::UniformId m_view_style;
        graphics::UniformId m_cascades;
        graphics::UniformId m_cascade_tiles;
        graphics::UniformId m_cascade_spans;
        graphics::UniformId m_shadow_style;
        graphics::UniformId m_ambient_sky;
        graphics::UniformId m_ambient_ground;
        graphics::UniformId m_environment;
    };
} // namespace star::rendering
