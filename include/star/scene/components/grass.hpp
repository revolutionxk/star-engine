#pragma once

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/scene/components/terrain.hpp"

namespace star::components {
    struct Grass {
        bool enabled{true};
        GroundLayer grows_on{GroundLayer::First};
        f32 thickness{90.0f};
        f32 steepest{38.0f};
        f32 height{0.42f};
        f32 height_change{0.55f};
        f32 width{0.02f};
        f32 lean{0.6f};
        Color3 root{0.05f, 0.09f, 0.02f};
        Color3 tip{0.36f, 0.46f, 0.13f};
        Color3 dry{0.55f, 0.47f, 0.2f};
        f32 dryness{0.25f};
        Vector2 wind{3.2f, 1.2f};
        f32 reach{70.0f};
        bool cast_shadow{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Grass> {
        using Grass = components::Grass;
        static constexpr std::string_view name = "Grass";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("grows_on", "Grows on", &Grass::grows_on) | components::GROUND_LAYERS |
                attr::Tooltip{"The material of the terrain that has it. Painting the ground plants it and pulls it"},
            field("thickness", "Thickness", &Grass::thickness) | attr::Speed{0.5f} | attr::Range{1.0f, 250.0f} |
                attr::Tooltip{"Blades in each square meter, seen from up close"},
            field("steepest", "Steepest", &Grass::steepest) | attr::Speed{0.25f} | attr::Range{0.0f, 90.0f} |
                attr::Tooltip{"Degrees of slope where it stops growing"},
            field("reach", "Reach", &Grass::reach) | attr::Speed{0.5f} | attr::Range{5.0f, 400.0f} |
                attr::Tooltip{"Meters from the camera to the last blade"},
            field("height", "Height", &Grass::height) | attr::Group{"Blades"} | attr::Speed{0.005f} |
                attr::Range{0.02f, 5.0f},
            field("height_change", "Unevenness", &Grass::height_change) | attr::Speed{0.005f} |
                attr::Range{0.0f, 1.0f} | attr::Tooltip{"How much shorter some of them are"},
            field("width", "Width", &Grass::width) | attr::Speed{0.001f} | attr::Range{0.002f, 0.5f},
            field("lean", "Lean", &Grass::lean) | attr::Speed{0.005f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How far they bend to one side by themselves"},
            field("wind", "Wind", &Grass::wind) | attr::Speed{0.05f} |
                attr::Tooltip{"Meters per second, towards the east and the south"},
            field("cast_shadow", "Cast shadow", &Grass::cast_shadow) |
                attr::Tooltip{"Shadows of every blade. It is expensive"},
            field("root", "Root", &Grass::root) | attr::Group{"Colors"} | attr::Color{},
            field("tip", "Tip", &Grass::tip) | attr::Color{}, field("dry", "Dry", &Grass::dry) | attr::Color{},
            field("dryness", "Dryness", &Grass::dryness) | attr::Speed{0.005f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How many of them are dry"},
            field("enabled", "Enabled", &Grass::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Grass);
