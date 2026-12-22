#include "star/rendering/sky/sun.hpp"

#include <algorithm>

#include "star/rendering/render_scene.hpp"
#include "star/rendering/sky/air.hpp"

namespace star::rendering {
    namespace detail {
        constexpr f32 MOONLIGHT = 0.012f;
        constexpr Vector3 MOON_COLOR{0.62f, 0.78f, 1.0f};
        constexpr f32 NIGHT_STARTS = 0.05f;
        constexpr f32 NIGHT_IS_FULL = -0.12f;

        LightSnapshot default_sun() {
            return {
                .type = LightSnapshot::Type::Directional,
                .direction = Vector3{-0.45f, -0.6f, -0.65f}.normalized(),
                .cast_shadows = true,
            };
        }
    } // namespace detail

    void light_from_sky(RenderScene& scene) {
        if (!scene.atmosphere)
            return;

        auto sun = std::ranges::find(scene.lights, LightSnapshot::Type::Directional, &LightSnapshot::type);
        if (sun == scene.lights.end())
            sun = scene.lights.insert(scene.lights.end(), detail::default_sun());

        auto& sky = *scene.atmosphere;
        sky.sun_direction = -sun->direction;
        sky.sun_light = Vector3{sun->color.x, sun->color.y, sun->color.z} * sun->intensity;
        sky.night = 1.0f - math::smoothstep(detail::NIGHT_IS_FULL, detail::NIGHT_STARTS, sky.sun_direction.y);
        sky.moon_light = detail::MOON_COLOR * (sun->intensity * detail::MOONLIGHT * sky.night);

        const auto air = Air::with_turbidity(sky.turbidity);
        const Vector3 sunlight = air.light_reaching_ground(sky.sun_direction.y);
        const bool is_day = sunlight.x > 0.0f;
        const Vector3 color =
            is_day ? sky.sun_light * sunlight : sky.moon_light * air.light_reaching_ground(-sky.sun_direction.y);
        sun->direction = is_day ? -sky.sun_direction : sky.sun_direction;
        sun->color = {color.x, color.y, color.z, 1.0f};
        sun->intensity = 1.0f;
    }
} // namespace star::rendering
