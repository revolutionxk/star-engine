#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/physics/collision_layers.hpp"

namespace star::physics {
    enum class RagdollState : u8 {
        Animated,
        Reacts,
        Alive,
        Limp
    };
} // namespace star::physics

namespace star::components {
    struct Ragdoll {
        physics::RagdollState state{physics::RagdollState::Animated};
        f32 mass{70.0f};
        f32 thickness{1.0f};
        f32 swing{50.0f};
        f32 twist{25.0f};
        f32 friction{0.8f};
        u8 layer{physics::DEFAULT_LAYER};

        f32 muscles{0.6f};
        f32 balance{0.6f};
        bool takes_steps{true};
        bool protects{true};
        f32 gets_up{2.0f};
        bool moves_entity{true};
        f32 recovers{0.4f};
        f32 weight{1.0f};

        Vector3 position;
        bool has_fallen{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Ragdoll> {
        using Ragdoll = components::Ragdoll;
        static constexpr std::string_view name = "Ragdoll";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("state", "State", &Ragdoll::state) | attr::EnumOptions("Animated", "Reacts", "Alive", "Limp") |
                attr::Tooltip{"Alive is a body of bones and muscles that follows the animation, keeps its balance and "
                              "feels what hits it. Reacts shows the animation, and that body only while something "
                              "hits it. Limp has no muscles"},
            field("mass", "Mass", &Ragdoll::mass) | attr::Speed{0.5f} | attr::Range{0.1f, 100000.0f} |
                attr::Tooltip{"Kilograms of the whole body"},
            field("thickness", "Thickness", &Ragdoll::thickness) | attr::Speed{0.01f} | attr::Range{0.1f, 4.0f} |
                attr::Tooltip{"Of the capsules around the bones, which start from the skin"},
            field("swing", "Swing", &Ragdoll::swing) | attr::Speed{0.5f} | attr::Range{0.0f, 170.0f} |
                attr::Tooltip{"How far each bone leans from its pose at rest, in degrees. Knees and elbows go further"},
            field("twist", "Twist", &Ragdoll::twist) | attr::Speed{0.5f} | attr::Range{0.0f, 170.0f},
            field("friction", "Friction", &Ragdoll::friction) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f},
            field("layer", "Layer", &Ragdoll::layer) | attr::CollisionLayer{},

            field("muscles", "Muscles", &Ragdoll::muscles) | attr::Group{"Alive"} | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f} | attr::Tooltip{"How strongly it follows the animation"},
            field("balance", "Balance", &Ragdoll::balance) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How hard it is to knock over"},
            field("takes_steps", "Takes steps", &Ragdoll::takes_steps) |
                attr::Tooltip{"Pushed while it stands, it staggers to stay on its feet"},
            field("protects", "Protects itself", &Ragdoll::protects) |
                attr::Tooltip{"Puts the arms out in a fall, and a hand where it was hit"},
            field("gets_up", "Gets up after", &Ragdoll::gets_up) | attr::Speed{0.05f} | attr::Range{0.0f, 600.0f} |
                attr::Tooltip{"Seconds on the ground. 0 stays there"},
            field("moves_entity", "Moves the entity", &Ragdoll::moves_entity) |
                attr::Tooltip{"The entity goes where the steps and the falls take the body"},
            field("weight", "Physics", &Ragdoll::weight) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much of the pose comes from the physics. The rest is the animation"},
            field("recovers", "Recovers in", &Ragdoll::recovers) | attr::Speed{0.01f} | attr::Range{0.0f, 10.0f} |
                attr::Tooltip{"Seconds to go from the physics back to the animation"},

            field("position", "Position", &Ragdoll::position) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"Where the hips are now"},
            field("has_fallen", "Has fallen", &Ragdoll::has_fallen) | attr::GameOnly{} | attr::Transient{});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Ragdoll);
