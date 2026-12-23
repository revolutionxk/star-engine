#pragma once

#include <string>

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/physics/joint_desc.hpp"

namespace star::components {
    struct Joint {
        physics::JointKind kind{physics::JointKind::Hinge};
        std::string other;
        Vector3 anchor{};
        Vector3 axis{0.0f, 1.0f, 0.0f};
        bool collides{false};
        f32 strength{0.0f};

        bool has_limits{false};
        f32 lowest{0.0f};
        f32 highest{90.0f};
        f32 swing{45.0f};
        f32 friction{0.0f};

        f32 length{0.0f};
        f32 bounce{2.0f};
        f32 damping{0.3f};

        physics::JointMotor motor{physics::JointMotor::Off};
        f32 goal{90.0f};
        f32 motor_strength{100000.0f};

        f32 value{0.0f};
        f32 force{0.0f};
        bool is_broken{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Joint> {
        using Joint = components::Joint;
        static constexpr std::string_view name = "Joint";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("kind", "Kind", &Joint::kind) |
                attr::EnumOptions("Fixed", "Ball", "Hinge", "Slider", "Spring", "Rope") |
                attr::Tooltip{"Ball turns every way, hinge around the axis, slider moves along it. A rope only pulls"},
            field("other", "Joined to", &Joint::other) | attr::EntityPath{} |
                attr::Tooltip{"The other body. Empty holds it to the world"},
            field("anchor", "Anchor", &Joint::anchor) | attr::Speed{0.02f} |
                attr::Tooltip{"Where they meet, from the center of this entity"},
            field("axis", "Axis", &Joint::axis) | attr::Speed{0.02f},
            field("collides", "Bodies collide", &Joint::collides) | attr::Tooltip{"Whether the two touch each other"},
            field("strength", "Breaks at", &Joint::strength) | attr::Speed{10.0f} | attr::Range{0.0f, 1.0e9f} |
                attr::Tooltip{"The force that tears it apart, in newtons. 0 never breaks"},

            field("has_limits", "Has limits", &Joint::has_limits) | attr::Group{"Limits"},
            field("lowest", "Lowest", &Joint::lowest) | attr::EnabledBy{"has_limits"} | attr::Speed{0.5f} |
                attr::Tooltip{"Degrees, or meters in a slider. 0 is where it starts"},
            field("highest", "Highest", &Joint::highest) | attr::EnabledBy{"has_limits"} | attr::Speed{0.5f},
            field("swing", "Swing", &Joint::swing) | attr::EnabledBy{"has_limits"} | attr::Speed{0.5f} |
                attr::Range{0.0f, 180.0f} | attr::Tooltip{"How far a ball leans away from the axis, in degrees"},
            field("friction", "Friction", &Joint::friction) | attr::Speed{1.0f} | attr::Range{0.0f, 1.0e9f} |
                attr::Tooltip{"What it takes to move it: newtons, or newton meters when it turns"},

            field("length", "Length", &Joint::length) | attr::Group{"Spring and rope"} | attr::Speed{0.02f} |
                attr::Range{0.0f, 10000.0f} | attr::Tooltip{"Meters between the two. 0 is the distance at the start"},
            field("bounce", "Bounces", &Joint::bounce) | attr::Speed{0.02f} | attr::Range{0.05f, 30.0f} |
                attr::Tooltip{"Times per second. Higher is a stiffer spring"},
            field("damping", "Damping", &Joint::damping) | attr::Speed{0.01f} | attr::Range{0.0f, 2.0f} |
                attr::Tooltip{"0 bounces forever, 1 stops without a bounce"},

            field("motor", "Motor", &Joint::motor) | attr::Group{"Motor"} |
                attr::EnumOptions("Off", "Speed", "Target") |
                attr::Tooltip{"Speed keeps moving. Target goes to an angle or a place and holds it"},
            field("goal", "Goal", &Joint::goal) | attr::Speed{0.5f} |
                attr::Tooltip{"Degrees for a hinge, meters for a slider. With Speed, in each second"},
            field("motor_strength", "Strength", &Joint::motor_strength) | attr::Speed{50.0f} |
                attr::Range{0.0f, 1.0e9f} |
                attr::Tooltip{"The most it pushes: newtons, or newton meters when it turns"},

            field("value", "Value", &Joint::value) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"The angle in degrees, or the distance in meters, now"},
            field("force", "Force", &Joint::force) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"The pull on it now, in newtons"},
            field("is_broken", "Is broken", &Joint::is_broken) | attr::GameOnly{} | attr::Transient{});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Joint);
