#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct NavigationAgent {
        f32 speed{3.5f};
        f32 acceleration{12.0f};
        f32 radius{0.3f};
        f32 height{1.8f};
        f32 stopping_distance{0.3f};
        f32 turn_speed{540.0f};
        bool avoids_others{true};

        Vector3 target;
        Vector3 velocity;
        bool has_target{false};
        bool has_arrived{false};
        bool is_lost{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::NavigationAgent> {
        using Agent = components::NavigationAgent;
        static constexpr std::string_view name = "NavigationAgent";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("speed", "Speed", &Agent::speed) | attr::Speed{0.05f} | attr::Range{0.0f, 100.0f} |
                attr::Tooltip{"Meters per second"},
            field("acceleration", "Acceleration", &Agent::acceleration) | attr::Speed{0.1f} |
                attr::Range{0.1f, 1000.0f},
            field("radius", "Radius", &Agent::radius) | attr::Speed{0.01f} | attr::Range{0.05f, 10.0f} |
                attr::Tooltip{"The room it keeps from other agents"},
            field("height", "Height", &Agent::height) | attr::Speed{0.01f} | attr::Range{0.1f, 20.0f},
            field("stopping_distance", "Stops at", &Agent::stopping_distance) | attr::Speed{0.01f} |
                attr::Range{0.05f, 100.0f} | attr::Tooltip{"Meters from the target"},
            field("turn_speed", "Turning speed", &Agent::turn_speed) | attr::Speed{2.0f} | attr::Range{0.0f, 3600.0f} |
                attr::Tooltip{"Degrees per second, to face where it goes. 0 leaves the rotation alone"},
            field("avoids_others", "Avoids others", &Agent::avoids_others),
            field("target", "Target", &Agent::target) | attr::GameOnly{} | attr::Transient{},
            field("velocity", "Velocity", &Agent::velocity) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"How it moves now, in meters per second"},
            field("has_target", "Has target", &Agent::has_target) | attr::GameOnly{} | attr::Transient{},
            field("has_arrived", "Has arrived", &Agent::has_arrived) | attr::GameOnly{} | attr::Transient{},
            field("is_lost", "Is lost", &Agent::is_lost) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"True when no path reaches the target"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::NavigationAgent);
