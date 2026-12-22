#include "star/rendering/sky/sky_uniforms.hpp"

#include <algorithm>

#include "star/rendering/render_scene.hpp"
#include "star/rendering/sky/air.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    f32 sky_view_height(const Viewport& viewport) {
        return std::clamp(0.3f + viewport.camera_position().y * 0.001f, 0.3f, 90.0f);
    }

    void SkyUniforms::resolve(graphics::DeviceContext& gpu) {
        if (m_view.is_valid())
            return;
        const auto vec4 = [&gpu](const std::string_view name) {
            return gpu.uniform(name, graphics::UniformType::Vec4);
        };
        m_rayleigh = vec4("u_airRayleigh");
        m_mie = vec4("u_airMie");
        m_ozone = vec4("u_airOzone");
        m_ground = vec4("u_airGround");
        m_sun_direction = vec4("u_skySunDir");
        m_sun_light = vec4("u_skySunLight");
        m_moon_light = vec4("u_skyMoonLight");
        m_view = vec4("u_skyView");
    }

    void SkyUniforms::upload(graphics::DeviceContext& gpu, const AtmosphereSnapshot& sky, const f32 height) const {
        const auto set = [&gpu](const graphics::UniformId id, const Vector3& value, const f32 w) {
            const Vector4 packed{value.x, value.y, value.z, w};
            gpu.set_uniform(id, &packed);
        };

        const auto air = Air::with_turbidity(sky.turbidity);
        set(m_rayleigh, air.rayleigh_scattering, 1.0f / air.rayleigh_height);
        set(m_mie, {air.haze_scattering, air.haze_extinction, 1.0f / air.haze_height}, air.haze_anisotropy);
        set(m_ozone, air.ozone_absorption, 0.0f);
        set(m_ground, sky.ground_color, 0.0f);

        constexpr f32 pi = math::Constantsf::pi;
        set(m_sun_direction, sky.sun_direction, 0.0f);
        set(m_sun_light, sky.sun_light * pi, 0.0f);
        set(m_moon_light, sky.moon_light * pi, sky.night);
        set(m_view, {height, radians(sky.sun_size * 0.5f), sky.stars}, 0.0f);
    }
} // namespace star::rendering
