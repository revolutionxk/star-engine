#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/physics/physics_world.hpp"

namespace star::components {
    struct RigidBody {
        physics::MotionType motion = physics::MotionType::Dynamic;
        bool locks_rotation = false;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::RigidBody> {
        static constexpr std::string_view name = "RigidBody";
        static constexpr bool is_component = true;
        static constexpr auto fields =
            std::make_tuple(field("motion", "Motion", &components::RigidBody::motion) |
                                attr::EnumOptions("Static", "Kinematic", "Dynamic"),
                            field("lock_rotation", "Lock rotation", &components::RigidBody::locks_rotation) |
                                attr::Tooltip{"Collisions never turn it, which keeps a character standing"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::RigidBody);
