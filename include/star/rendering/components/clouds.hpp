#pragma once

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Clouds {
        bool enabled{true};
        f32 coverage{0.45f};
        f32 density{1.0f};
        f32 height{1200.0f};
        f32 thickness{1600.0f};
        f32 size{1.0f};
        f32 wisps{0.4f};
        Vector2 wind{8.0f, 3.0f};
        Color3 color{1.0f, 1.0f, 1.0f};
        f32 shadows{0.8f};

        [[nodiscard]] bool operator==(const Clouds&) const = default;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Clouds> {
        using Clouds = components::Clouds;
        static constexpr std::string_view name = "Clouds";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("coverage", "Coverage", &Clouds::coverage) | attr::Speed{0.005f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much of the sky they fill"},
            field("density", "Density", &Clouds::density) | attr::Speed{0.01f} | attr::Range{0.05f, 5.0f} |
                attr::Tooltip{"How much light they stop. Low is mist, high is a storm"},
            field("height", "Height", &Clouds::height) | attr::Speed{5.0f} | attr::Range{100.0f, 12000.0f} |
                attr::Tooltip{"Meters from the origin to where they start"},
            field("thickness", "Thickness", &Clouds::thickness) | attr::Speed{5.0f} | attr::Range{100.0f, 8000.0f} |
                attr::Tooltip{"Meters from the lowest to the highest"},
            field("size", "Size", &Clouds::size) | attr::Speed{0.01f} | attr::Range{0.1f, 10.0f},
            field("wisps", "Wisps", &Clouds::wisps) | attr::Speed{0.005f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How frayed the edges are"},
            field("wind", "Wind", &Clouds::wind) | attr::Speed{0.1f} |
                attr::Tooltip{"Meters per second, towards the east and the south"},
            field("color", "Color", &Clouds::color) | attr::Color{},
            field("shadows", "Shadows", &Clouds::shadows) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How dark the ground below them gets"},
            field("enabled", "Enabled", &Clouds::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Clouds);
