#pragma once
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct IndirectLightVolume {
        Vector3 size{12.0f, 6.0f, 12.0f};
        f32 spacing = 1.5f;
        f32 brightness = 1.0f;
        bool enabled = true;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::IndirectLightVolume> {
        static constexpr std::string_view name = "IndirectLightVolume";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("size", "Size", &components::IndirectLightVolume::size) | attr::Speed{0.1f} |
                attr::Range{0.5f, 1000.f} |
                attr::Tooltip{
                    "Meters across. It stands on the entity, so put that on the floor and cover the whole room"},
            field("spacing", "Spacing", &components::IndirectLightVolume::spacing) | attr::Speed{0.05f} |
                attr::Range{0.25f, 20.f} |
                attr::Tooltip{"Meters between the points that gather light. Closer is finer and takes longer"},
            field("brightness", "Brightness", &components::IndirectLightVolume::brightness) | attr::Speed{0.01f} |
                attr::Range{0.f, 8.f},
            field("enabled", "Enabled", &components::IndirectLightVolume::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::IndirectLightVolume);
