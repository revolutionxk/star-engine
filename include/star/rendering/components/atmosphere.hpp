#pragma once
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Atmosphere {
        f32 turbidity = 2.0f;
        Color3 ground_color{0.15f, 0.15f, 0.15f};
        f32 sun_size = 0.53f;
        f32 stars = 1.0f;
        bool enabled = true;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Atmosphere> {
        static constexpr std::string_view name = "Atmosphere";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("turbidity", "Turbidity", &components::Atmosphere::turbidity) | attr::Speed{0.02f} |
                attr::Range{1.f, 10.f} | attr::Tooltip{"How much haze is in the air. 1 is none, 2 is a clear day"},
            field("ground_color", "Ground Color", &components::Atmosphere::ground_color) | attr::Color{},
            field("sun_size", "Sun Size", &components::Atmosphere::sun_size) | attr::Speed{0.01f} |
                attr::Range{0.1f, 10.f} | attr::Tooltip{"Degrees across. The real sun has 0.53"},
            field("stars", "Stars", &components::Atmosphere::stars) | attr::Speed{0.02f} | attr::Range{0.f, 10.f},
            field("enabled", "Enabled", &components::Atmosphere::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Atmosphere);
