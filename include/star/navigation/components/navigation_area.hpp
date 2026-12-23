#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct NavigationArea {
        Vector3 size{40.0f, 10.0f, 40.0f};
        f32 radius{0.3f};
        f32 height{1.8f};
        f32 step_height{0.3f};
        f32 max_slope{45.0f};

        [[nodiscard]] bool operator==(const NavigationArea&) const = default;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::NavigationArea> {
        using Area = components::NavigationArea;
        static constexpr std::string_view name = "NavigationArea";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("size", "Size", &Area::size) | attr::Speed{0.25f} |
                attr::Tooltip{"Meters, around the entity. Agents find their way over the colliders inside of it"},
            field("radius", "Agent radius", &Area::radius) | attr::Speed{0.01f} | attr::Range{0.1f, 10.0f} |
                attr::Tooltip{"How far from the walls they walk. The narrowest passage is twice this"},
            field("height", "Agent height", &Area::height) | attr::Speed{0.01f} | attr::Range{0.2f, 20.0f},
            field("step_height", "Step height", &Area::step_height) | attr::Speed{0.01f} | attr::Range{0.0f, 5.0f},
            field("max_slope", "Steepest slope", &Area::max_slope) | attr::Speed{0.5f} | attr::Range{0.0f, 80.0f} |
                attr::Tooltip{"In degrees"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::NavigationArea);
