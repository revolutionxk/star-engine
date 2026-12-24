#pragma once

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Water {
        bool enabled{true};
        Vector2 size{60.0f, 60.0f};
        f32 depth{20.0f};
        f32 wave_height{0.35f};
        f32 wave_length{9.0f};
        f32 direction{30.0f};
        f32 choppiness{0.8f};
        f32 ripples{0.6f};
        Color3 color{0.035f, 0.14f, 0.15f};
        f32 clarity{4.0f};
        f32 foam{0.6f};
        bool floats{true};
        f32 density{1000.0f};
        f32 drag{0.6f};
        Vector2 flow{0.0f, 0.0f};

        f32 clock{0.0f};
        f32 shown_clock{0.0f};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Water> {
        using Water = components::Water;
        static constexpr std::string_view name = "Water";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("size", "Size", &Water::size) | attr::Speed{0.5f} |
                attr::Tooltip{"Meters to the east and to the south, with the entity in the middle. It never turns"},
            field("depth", "Depth", &Water::depth) | attr::Speed{0.1f} | attr::Range{0.0f, 10000.0f} |
                attr::Tooltip{"Meters below the surface where things still float"},
            field("wave_height", "Height", &Water::wave_height) | attr::Group{"Waves"} | attr::Speed{0.01f} |
                attr::Range{0.0f, 30.0f} | attr::Tooltip{"Meters from the bottom to the top of the tallest"},
            field("wave_length", "Length", &Water::wave_length) | attr::Speed{0.05f} | attr::Range{0.5f, 500.0f} |
                attr::Tooltip{"Meters from one to the next. Longer ones travel faster"},
            field("direction", "Direction", &Water::direction) | attr::Speed{1.0f} |
                attr::Tooltip{"Degrees from the east, turning to the south"},
            field("choppiness", "Choppiness", &Water::choppiness) | attr::Speed{0.005f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"0 is round, 1 has sharp tops"},
            field("ripples", "Ripples", &Water::ripples) | attr::Speed{0.005f} | attr::Range{0.0f, 2.0f} |
                attr::Tooltip{"Small waves that only bend the light"},
            field("color", "Color", &Water::color) | attr::Group{"Look"} | attr::Color{},
            field("clarity", "Clarity", &Water::clarity) | attr::Speed{0.05f} | attr::Range{0.05f, 200.0f} |
                attr::Tooltip{"Meters until half of what is below fades away"},
            field("foam", "Foam", &Water::foam) | attr::Speed{0.005f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"Along the shore and on the sharpest tops"},
            field("floats", "Things float", &Water::floats) | attr::Group{"Physics"},
            field("density", "Density", &Water::density) | attr::EnabledBy{"floats"} | attr::Speed{5.0f} |
                attr::Range{1.0f, 20000.0f} |
                attr::Tooltip{"Kilograms in a cubic meter. Bodies that weigh less than that for their size float"},
            field("drag", "Drag", &Water::drag) | attr::EnabledBy{"floats"} | attr::Speed{0.01f} |
                attr::Range{0.0f, 10.0f},
            field("flow", "Flow", &Water::flow) | attr::EnabledBy{"floats"} | attr::Speed{0.05f} |
                attr::Tooltip{"Meters per second that it carries things, to the east and to the south"},
            field("enabled", "Enabled", &Water::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Water);
