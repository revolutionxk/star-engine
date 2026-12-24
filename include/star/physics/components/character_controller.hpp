#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/physics/collision_layers.hpp"

namespace star::components {
    struct CharacterController {
        f32 height{1.8f};
        f32 radius{0.3f};
        f32 step_height{0.3f};
        f32 max_slope{50.0f};
        f32 acceleration{40.0f};
        f32 air_control{0.25f};
        f32 gravity{1.0f};
        f32 mass{70.0f};
        f32 strength{100.0f};
        u8 layer{physics::DEFAULT_LAYER};

        Vector3 walk;
        Vector3 velocity;
        Vector3 ground_normal{0.0f, 1.0f, 0.0f};
        bool is_on_ground{false};
        f32 submerged{0.0f};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::CharacterController> {
        using Controller = components::CharacterController;
        static constexpr std::string_view name = "CharacterController";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("height", "Height", &Controller::height) | attr::Speed{0.01f} | attr::Range{0.1f, 20.0f} |
                attr::Tooltip{"In meters, from the feet, where the entity is. A lower one crouches"},
            field("radius", "Radius", &Controller::radius) | attr::Speed{0.01f} | attr::Range{0.05f, 10.0f},
            field("step_height", "Step height", &Controller::step_height) | attr::Speed{0.01f} |
                attr::Range{0.0f, 5.0f} | attr::Tooltip{"The highest step it climbs without a jump, in meters"},
            field("max_slope", "Steepest slope", &Controller::max_slope) | attr::Speed{0.5f} |
                attr::Range{0.0f, 89.0f} | attr::Tooltip{"In degrees. It slides down anything steeper"},
            field("acceleration", "Acceleration", &Controller::acceleration) | attr::Speed{0.5f} |
                attr::Range{0.0f, 1000.0f} | attr::Tooltip{"How fast it reaches the speed it wants"},
            field("air_control", "Air control", &Controller::air_control) | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f} | attr::Tooltip{"How much of the acceleration it keeps in the air"},
            field("gravity", "Gravity", &Controller::gravity) | attr::Speed{0.01f} | attr::Range{-10.0f, 10.0f} |
                attr::Tooltip{"1 falls like everything else"},
            field("mass", "Mass", &Controller::mass) | attr::Speed{0.5f} | attr::Range{0.1f, 10000.0f} |
                attr::Tooltip{"In kilograms. It weighs on what it stands on"},
            field("strength", "Strength", &Controller::strength) | attr::Speed{1.0f} | attr::Range{0.0f, 100000.0f} |
                attr::Tooltip{"How hard it pushes what is in the way, in newtons"},
            field("layer", "Layer", &Controller::layer) | attr::CollisionLayer{} |
                attr::Tooltip{"What it can touch. The layers are in the settings of the project"},
            field("walk", "Walk", &Controller::walk) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"The speed it wants along the ground, in meters per second. In water, up and down too"},
            field("velocity", "Velocity", &Controller::velocity) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"How it moves now, in meters per second. Change it for a jump or a hit"},
            field("ground_normal", "Ground normal", &Controller::ground_normal) | attr::GameOnly{} | attr::Transient{},
            field("on_ground", "On ground", &Controller::is_on_ground) | attr::GameOnly{} | attr::Transient{},
            field("submerged", "Submerged", &Controller::submerged) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"How much of it is under water, from 0 to 1. It swims from 0.6"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::CharacterController);
