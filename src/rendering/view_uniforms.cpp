#include "star/rendering/view_uniforms.hpp"

namespace star::rendering {
    void ViewUniforms::resolve(graphics::DeviceContext& gpu) {
        using graphics::UniformRate;
        using graphics::UniformType;
        const auto vec4 = [&gpu](const std::string_view name, const u16 count = 1) {
            return gpu.uniform(name, UniformType::Vec4, count, UniformRate::View);
        };
        const auto mat4 = [&gpu](const std::string_view name, const u16 count = 1) {
            return gpu.uniform(name, UniformType::Mat4, count, UniformRate::View);
        };
        m_eye = vec4("u_eye");
        m_screen = vec4("u_screen");
        m_time = vec4("u_time");
        m_quality = vec4("u_quality");
        m_view_proj_now = mat4("u_viewProjNow");
        m_view_proj_before = mat4("u_viewProjBefore");
        m_world_to_view = mat4("u_worldToView");
        m_lens = vec4("u_lens");
        m_sun_direction = vec4("u_sunDirection");
        m_sun_color = vec4("u_sunColor");
        m_light_grid = vec4("u_lightGrid");
        m_view_style = vec4("u_viewStyle");
        m_view_mode = vec4("u_viewMode");
        m_detail = vec4("u_detail");
        m_decals = vec4("u_decals");
        m_cloud_shadow = vec4("u_cloudShadow");
        m_cloud_shadow_table = vec4("u_cloudShadowTable");
        m_cascades = mat4("u_cascades", MAX_SHADOW_CASCADES);
        m_cascade_tiles = vec4("u_cascadeTiles", MAX_SHADOW_CASCADES);
        m_cascade_spans = vec4("u_cascadeSpans", MAX_SHADOW_CASCADES);
        m_shadow_style = vec4("u_shadowStyle");
        m_ambient_sky = vec4("u_ambientSky");
        m_ambient_ground = vec4("u_ambientGround");
        m_environment = vec4("u_environment");
        m_fog_reach = vec4("u_fogReach");
        m_fog_size = vec4("u_fogSize");
        m_underwater = vec4("u_underwater");
        m_water_area = vec4("u_waterArea");
        m_water_level = vec4("u_waterLevel");
        m_volume_places = vec4("u_volumePlace", IndirectLight::MOST_VOLUMES);
        m_volume_counts = vec4("u_volumeCounts", IndirectLight::MOST_VOLUMES);
        m_volume_looks = vec4("u_volumeLook", IndirectLight::MOST_VOLUMES);
        m_volume_style = vec4("u_volumeStyle");
        m_probe_eyes = vec4("u_probeEye", MOST_REFLECTION_PROBES);
        m_probe_lows = vec4("u_probeLow", MOST_REFLECTION_PROBES);
        m_probe_highs = vec4("u_probeHigh", MOST_REFLECTION_PROBES);
        m_probe_count = vec4("u_probeCount");
    }

    void ViewUniforms::upload_frame(graphics::DeviceContext& gpu, const u32 view_id, const Vector4& time,
                                    const Vector4& quality) {
        if (!m_eye.is_valid())
            resolve(gpu);
        gpu.set_view_uniform(view_id, m_time, &time);
        gpu.set_view_uniform(view_id, m_quality, &quality);
    }

    void ViewUniforms::upload(graphics::DeviceContext& gpu, const u32 view_id, const ViewValues& values) {
        if (!m_eye.is_valid())
            resolve(gpu);
        upload_frame(gpu, view_id, values.time, values.quality);
        gpu.set_view_uniform(view_id, m_eye, &values.eye);
        gpu.set_view_uniform(view_id, m_screen, &values.screen);
        gpu.set_view_uniform(view_id, m_view_proj_now, &values.view_proj_now);
        gpu.set_view_uniform(view_id, m_view_proj_before, &values.view_proj_before);
        gpu.set_view_uniform(view_id, m_world_to_view, &values.world_to_view);
        gpu.set_view_uniform(view_id, m_lens, &values.lens);
        gpu.set_view_uniform(view_id, m_sun_direction, &values.sun_direction);
        gpu.set_view_uniform(view_id, m_sun_color, &values.sun_color);
        gpu.set_view_uniform(view_id, m_light_grid, &values.light_grid);
        gpu.set_view_uniform(view_id, m_view_style, &values.view_style);
        gpu.set_view_uniform(view_id, m_view_mode, &values.view_mode);
        gpu.set_view_uniform(view_id, m_detail, &values.detail);
        gpu.set_view_uniform(view_id, m_decals, &values.decals);
        gpu.set_view_uniform(view_id, m_cloud_shadow, &values.cloud_shadow);
        gpu.set_view_uniform(view_id, m_cloud_shadow_table, &values.cloud_shadow_table);
        gpu.set_view_uniform(view_id, m_cascades, values.cascades.data(), MAX_SHADOW_CASCADES);
        gpu.set_view_uniform(view_id, m_cascade_tiles, values.cascade_tiles.data(), MAX_SHADOW_CASCADES);
        gpu.set_view_uniform(view_id, m_cascade_spans, values.cascade_spans.data(), MAX_SHADOW_CASCADES);
        gpu.set_view_uniform(view_id, m_shadow_style, &values.shadow_style);
        gpu.set_view_uniform(view_id, m_ambient_sky, &values.ambient_sky);
        gpu.set_view_uniform(view_id, m_ambient_ground, &values.ambient_ground);
        gpu.set_view_uniform(view_id, m_environment, &values.environment);
        gpu.set_view_uniform(view_id, m_fog_reach, &values.fog_reach);
        gpu.set_view_uniform(view_id, m_fog_size, &values.fog_size);
        gpu.set_view_uniform(view_id, m_underwater, &values.underwater);
        gpu.set_view_uniform(view_id, m_water_area, &values.water_area);
        gpu.set_view_uniform(view_id, m_water_level, &values.water_level);
        gpu.set_view_uniform(view_id, m_volume_places, values.volume_places.data(), IndirectLight::MOST_VOLUMES);
        gpu.set_view_uniform(view_id, m_volume_counts, values.volume_counts.data(), IndirectLight::MOST_VOLUMES);
        gpu.set_view_uniform(view_id, m_volume_looks, values.volume_looks.data(), IndirectLight::MOST_VOLUMES);
        gpu.set_view_uniform(view_id, m_volume_style, &values.volume_style);
        gpu.set_view_uniform(view_id, m_probe_eyes, values.probe_eyes.data(), MOST_REFLECTION_PROBES);
        gpu.set_view_uniform(view_id, m_probe_lows, values.probe_lows.data(), MOST_REFLECTION_PROBES);
        gpu.set_view_uniform(view_id, m_probe_highs, values.probe_highs.data(), MOST_REFLECTION_PROBES);
        gpu.set_view_uniform(view_id, m_probe_count, &values.probe_count);
    }
} // namespace star::rendering
