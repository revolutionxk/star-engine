#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/physics/physics_world.hpp"

namespace star::components {
    struct Collider {
        physics::ColliderShape shape = physics::ColliderShape::Box;
        Vector3 center{};
        Vector3 half_extents{0.5f, 0.5f, 0.5f};
        f32 radius = 0.5f;
        f32 half_height = 0.5f;
        f32 friction = 0.5f;
        f32 restitution = 0.0f;
        bool is_trigger = false;
        u8 layer = physics::DEFAULT_LAYER;
        Handle<resources::Mesh> mesh{};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Collider> {
        using Collider = components::Collider;
        static constexpr std::string_view name = "Collider";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("shape", "Shape", &Collider::shape) | attr::EnumOptions("Box", "Sphere", "Capsule", "Hull", "Mesh") |
                attr::Tooltip{"Hull wraps the mesh and can fall. Mesh is exact, for what the physics does not push"},
            field("center", "Center", &Collider::center) | attr::Speed{0.05f},
            field("half_extents", "Half size", &Collider::half_extents) | attr::Speed{0.05f},
            field("radius", "Radius", &Collider::radius) | attr::Speed{0.05f} | attr::Range{0.01f, 1000.0f},
            field("half_height", "Half height", &Collider::half_height) | attr::Speed{0.05f} |
                attr::Range{0.01f, 1000.0f},
            field("friction", "Friction", &Collider::friction) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f},
            field("restitution", "Bounciness", &Collider::restitution) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f},
            field("trigger", "Trigger", &Collider::is_trigger) |
                attr::Tooltip{"Objects pass through it, and scripts hear who enters and leaves"},
            field("layer", "Layer", &Collider::layer) | attr::CollisionLayer{} |
                attr::Tooltip{"What it can touch. The layers are in the settings of the project"});
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const Collider& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, Collider& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::Collider);
