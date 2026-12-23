#pragma once
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Light {
        enum class Type {
            Directional,
            Point,
            Spot,
            Area
        };

        Type type = Type::Directional;
        Color4 color{1.0f, 1.0f, 1.0f, 1.0f};
        f32 intensity{1.0f};
        f32 ambient_intensity{0.03f};

        f32 range{10.0f};

        f32 inner_cone_angle_deg{30.0f};
        f32 outer_cone_angle_deg{45.0f};

        f32 width{1.0f};
        f32 height{1.0f};

        bool cast_shadows{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Light> {
        static constexpr std::string_view name = "Light";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("type", "Type", &components::Light::type) | attr::EnumOptions{"Directional", "Point", "Spot", "Area"},
            field("color", "Color", &components::Light::color) | attr::Color{},
            field("intensity", "Intensity", &components::Light::intensity) | attr::Speed{0.01f} |
                attr::Range{0.f, 100.f},
            field("ambient", "Ambient", &components::Light::ambient_intensity) | attr::Speed{0.001f} |
                attr::Range{0.f, 1.f},
            field("range", "Range", &components::Light::range) | attr::Speed{0.05f} | attr::Range{0.1f, 1000.f},
            field("inner_angle_deg", "Inner angle", &components::Light::inner_cone_angle_deg) | attr::Speed{0.25f} |
                attr::Range{0.f, 89.f},
            field("outer_angle_deg", "Outer angle", &components::Light::outer_cone_angle_deg) | attr::Speed{0.25f} |
                attr::Range{0.1f, 89.9f},
            field("width", "Width", &components::Light::width) | attr::Speed{0.01f} | attr::Range{0.01f, 100.f} |
                attr::Tooltip{"Meters of an area light, such as a window or a tube"},
            field("height", "Height", &components::Light::height) | attr::Speed{0.01f} | attr::Range{0.01f, 100.f},
            field("shadows", "Casts shadows", &components::Light::cast_shadows));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Light);
