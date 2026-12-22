#pragma once
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Fog {
        f32 density = 0.02f;
        Color3 color{1.0f, 1.0f, 1.0f};
        f32 scattering = 0.6f;
        f32 base_height = 0.0f;
        f32 thinning = 0.08f;
        f32 ambient = 1.0f;
        f32 distance = 120.0f;
        bool enabled = true;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Fog> {
        static constexpr std::string_view name = "Fog";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("density", "Density", &components::Fog::density) | attr::Speed{0.001f} | attr::Range{0.f, 1.f} |
                attr::Tooltip{"Light lost in each meter. 0.02 is a hazy room, 0.2 is thick smoke"},
            field("color", "Color", &components::Fog::color) | attr::Color{},
            field("scattering", "Forward scattering", &components::Fog::scattering) | attr::Speed{0.01f} |
                attr::Range{-0.9f, 0.9f} | attr::Tooltip{"Higher makes beams brighter when you look towards the light"},
            field("base_height", "Base height", &components::Fog::base_height) | attr::Speed{0.05f} |
                attr::Tooltip{"Below this height the fog has its full density"},
            field("thinning", "Thins with height", &components::Fog::thinning) | attr::Speed{0.005f} |
                attr::Range{0.f, 4.f},
            field("ambient", "Ambient light", &components::Fog::ambient) | attr::Speed{0.01f} | attr::Range{0.f, 4.f},
            field("distance", "Distance", &components::Fog::distance) | attr::Speed{1.f} | attr::Range{10.f, 1000.f} |
                attr::Tooltip{"How far beams of light are drawn. Nearer is sharper"},
            field("enabled", "Enabled", &components::Fog::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Fog);
