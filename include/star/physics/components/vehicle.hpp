#pragma once

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Vehicle {
        f32 torque{500.0f};
        f32 top_rpm{6000.0f};
        f32 brakes{1500.0f};
        f32 hand_brake_torque{4000.0f};
        f32 sway_bar{1500.0f};
        f32 low_weight{0.4f};
        f32 most_lean{180.0f};

        f32 throttle{0.0f};
        f32 steer{0.0f};
        f32 brake{0.0f};
        f32 hand_brake{0.0f};
        f32 speed{0.0f};
        f32 rpm{0.0f};
        i32 gear{0};
    };

    struct Wheel {
        f32 radius{0.35f};
        f32 width{0.25f};
        bool drives{true};
        f32 steers{0.0f};
        bool has_hand_brake{false};
        f32 grip{1.0f};
        f32 travel{0.3f};
        f32 stiffness{1.6f};
        f32 damping{0.5f};

        f32 slip{0.0f};
        bool is_on_ground{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Vehicle> {
        using Vehicle = components::Vehicle;
        static constexpr std::string_view name = "Vehicle";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("torque", "Torque", &Vehicle::torque) | attr::Speed{5.0f} | attr::Range{0.0f, 20000.0f} |
                attr::Tooltip{"How hard the engine turns, in newton meters. A small car has 150, a strong one 500"},
            field("top_rpm", "Top rpm", &Vehicle::top_rpm) | attr::Speed{50.0f} | attr::Range{1500.0f, 20000.0f} |
                attr::Tooltip{"Turns of the engine in a minute. More of them, more speed in each gear"},
            field("brakes", "Brake torque", &Vehicle::brakes) | attr::Speed{10.0f} | attr::Range{0.0f, 50000.0f} |
                attr::Tooltip{"Newton meters on each wheel"},
            field("hand_brake_torque", "Hand brake torque", &Vehicle::hand_brake_torque) | attr::Speed{10.0f} |
                attr::Range{0.0f, 50000.0f} | attr::Tooltip{"Newton meters on the wheels that have it"},
            field("low_weight", "Low weight", &Vehicle::low_weight) | attr::Group{"Balance"} | attr::Speed{0.01f} |
                attr::Range{-5.0f, 5.0f} |
                attr::Tooltip{"Meters that the weight sits below the middle. More of it is harder to tip over"},
            field("sway_bar", "Sway bar", &Vehicle::sway_bar) | attr::Speed{10.0f} | attr::Range{0.0f, 100000.0f} |
                attr::Tooltip{"Ties the wheels of each pair, so that it leans less in the curves"},
            field("most_lean", "Most lean", &Vehicle::most_lean) | attr::Speed{0.5f} | attr::Range{0.0f, 180.0f} |
                attr::Tooltip{"Degrees that it can lean to any side. 180 lets it roll over"},
            field("throttle", "Throttle", &Vehicle::throttle) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"From -1 to 1. Against the way it is moving, it brakes first"},
            field("steer", "Steer", &Vehicle::steer) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"From -1, left, to 1, right"},
            field("brake", "Brake", &Vehicle::brake) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"From 0 to 1"},
            field("hand_brake", "Hand brake", &Vehicle::hand_brake) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"From 0 to 1"},
            field("speed", "Speed", &Vehicle::speed) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"Meters per second, negative backwards"},
            field("rpm", "Rpm", &Vehicle::rpm) | attr::GameOnly{} | attr::Transient{},
            field("gear", "Gear", &Vehicle::gear) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"-1 is reverse and 0 neutral"});
    };

    template<>
    struct reflection::TypeInfo<components::Wheel> {
        using Wheel = components::Wheel;
        static constexpr std::string_view name = "Wheel";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("radius", "Radius", &Wheel::radius) | attr::Speed{0.005f} | attr::Range{0.05f, 10.0f},
            field("width", "Width", &Wheel::width) | attr::Speed{0.005f} | attr::Range{0.02f, 10.0f},
            field("grip", "Grip", &Wheel::grip) | attr::Speed{0.01f} | attr::Range{0.0f, 5.0f} |
                attr::Tooltip{"Less slides, more sticks. What it rolls on counts too"},
            field("drives", "Drives", &Wheel::drives) | attr::Tooltip{"The engine turns it"},
            field("steers", "Steers", &Wheel::steers) | attr::Speed{0.5f} | attr::Range{-80.0f, 80.0f} |
                attr::Tooltip{"Degrees to each side. Below 0 it turns the other way, like the back of a forklift"},
            field("has_hand_brake", "Hand brake", &Wheel::has_hand_brake),
            field("travel", "Travel", &Wheel::travel) | attr::Group{"Suspension"} | attr::Speed{0.005f} |
                attr::Range{0.01f, 5.0f} | attr::Tooltip{"Meters between fully up and fully down"},
            field("stiffness", "Stiffness", &Wheel::stiffness) | attr::Speed{0.01f} | attr::Range{0.3f, 20.0f} |
                attr::Tooltip{"Times it would bounce in a second. A car has 1.5, a race car 4"},
            field("damping", "Damping", &Wheel::damping) | attr::Speed{0.01f} | attr::Range{0.0f, 2.0f} |
                attr::Tooltip{"0 keeps bouncing, 1 settles at once"},
            field("slip", "Slip", &Wheel::slip) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"How much it slides, from 0. Above 0.2 it squeals"},
            field("on_ground", "On ground", &Wheel::is_on_ground) | attr::GameOnly{} | attr::Transient{});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Vehicle);
STAR_REGISTER_COMPONENT(star::components::Wheel);
