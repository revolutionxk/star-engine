#pragma once
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct ReflectionProbe {
        Vector3 size{12.0f, 6.0f, 12.0f};
        f32 height = 1.6f;
        f32 fade = 0.5f;
        f32 brightness = 1.0f;
        bool enabled = true;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::ReflectionProbe> {
        static constexpr std::string_view name = "ReflectionProbe";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("size", "Size", &components::ReflectionProbe::size) | attr::Speed{0.1f} | attr::Range{0.5f, 1000.f} |
                attr::Tooltip{
                    "Meters across. It stands on the entity. Match the walls, reflections are fitted to them"},
            field("height", "Eye height", &components::ReflectionProbe::height) | attr::Speed{0.05f} |
                attr::Range{0.f, 500.f} |
                attr::Tooltip{"Meters above the entity from where the room is seen. Keep it out of objects"},
            field("fade", "Fade", &components::ReflectionProbe::fade) | attr::Speed{0.02f} | attr::Range{0.01f, 50.f} |
                attr::Tooltip{"Meters outside the box where the reflections disappear"},
            field("brightness", "Brightness", &components::ReflectionProbe::brightness) | attr::Speed{0.01f} |
                attr::Range{0.f, 8.f},
            field("enabled", "Enabled", &components::ReflectionProbe::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::ReflectionProbe);
