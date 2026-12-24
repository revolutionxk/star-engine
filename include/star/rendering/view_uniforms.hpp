#pragma once

#include <array>

#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/indirect/indirect_light.hpp"
#include "star/rendering/shadow_settings.hpp"

namespace star::rendering {
    inline constexpr u32 MOST_REFLECTION_PROBES = 8;

    struct ViewValues {
        Vector4 eye;
        Vector4 screen;
        Vector4 time;
        Vector4 quality;
        Matrix4 view_proj_now;
        Matrix4 view_proj_before;
        Matrix4 world_to_view;
        Vector4 lens;

        Vector4 sun_direction;
        Vector4 sun_color;
        Vector4 light_grid;
        Vector4 view_style;
        Vector4 view_mode;
        Vector4 detail{0.0f, 1.0f, 1.0f, 1.0f};
        Vector4 decals{};
        Vector4 cloud_shadow{};
        Vector4 cloud_shadow_table{};

        std::array<Matrix4, MAX_SHADOW_CASCADES> cascades{};
        std::array<Vector4, MAX_SHADOW_CASCADES> cascade_tiles{};
        std::array<Vector4, MAX_SHADOW_CASCADES> cascade_spans{};
        Vector4 shadow_style;

        Vector4 ambient_sky;
        Vector4 ambient_ground;
        Vector4 environment;
        Vector4 fog_reach;
        Vector4 fog_size;
        Vector4 underwater{};
        Vector4 water_area{};
        Vector4 water_level{};

        std::array<Vector4, IndirectLight::MOST_VOLUMES> volume_places{};
        std::array<Vector4, IndirectLight::MOST_VOLUMES> volume_counts{};
        std::array<Vector4, IndirectLight::MOST_VOLUMES> volume_looks{};
        Vector4 volume_style{0.0f, 1.0f, 0.0f, 0.0f};

        std::array<Vector4, MOST_REFLECTION_PROBES> probe_eyes{};
        std::array<Vector4, MOST_REFLECTION_PROBES> probe_lows{};
        std::array<Vector4, MOST_REFLECTION_PROBES> probe_highs{};
        Vector4 probe_count{0.0f, 0.0f, 0.0f, 0.0f};
    };

    class ViewUniforms {
      public:
        void upload(graphics::DeviceContext& gpu, u32 view_id, const ViewValues& values);
        void upload_frame(graphics::DeviceContext& gpu, u32 view_id, const Vector4& time, const Vector4& quality);

      private:
        void resolve(graphics::DeviceContext& gpu);

        graphics::UniformId m_eye;
        graphics::UniformId m_screen;
        graphics::UniformId m_time;
        graphics::UniformId m_quality;
        graphics::UniformId m_view_proj_now;
        graphics::UniformId m_view_proj_before;
        graphics::UniformId m_world_to_view;
        graphics::UniformId m_lens;
        graphics::UniformId m_sun_direction;
        graphics::UniformId m_sun_color;
        graphics::UniformId m_light_grid;
        graphics::UniformId m_view_style;
        graphics::UniformId m_view_mode;
        graphics::UniformId m_detail;
        graphics::UniformId m_decals;
        graphics::UniformId m_cloud_shadow;
        graphics::UniformId m_cloud_shadow_table;
        graphics::UniformId m_cascades;
        graphics::UniformId m_cascade_tiles;
        graphics::UniformId m_cascade_spans;
        graphics::UniformId m_shadow_style;
        graphics::UniformId m_ambient_sky;
        graphics::UniformId m_ambient_ground;
        graphics::UniformId m_environment;
        graphics::UniformId m_fog_reach;
        graphics::UniformId m_fog_size;
        graphics::UniformId m_underwater;
        graphics::UniformId m_water_area;
        graphics::UniformId m_water_level;
        graphics::UniformId m_volume_places;
        graphics::UniformId m_volume_counts;
        graphics::UniformId m_volume_looks;
        graphics::UniformId m_volume_style;
        graphics::UniformId m_probe_eyes;
        graphics::UniformId m_probe_lows;
        graphics::UniformId m_probe_highs;
        graphics::UniformId m_probe_count;
    };
} // namespace star::rendering
