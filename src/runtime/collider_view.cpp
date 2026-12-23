#include "star/runtime/collider_view.hpp"

#include <algorithm>

#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/collider_outline.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/runtime/collision_meshes.hpp"

namespace star::runtime {
    using physics::ColliderShape;
    using physics::MotionType;

    constexpr Color4 STILL_COLOR{0.08f, 0.62f, 0.14f, 1.0f};
    constexpr Color4 FALLING_COLOR{0.95f, 0.24f, 0.03f, 1.0f};
    constexpr Color4 CARRIED_COLOR{0.06f, 0.3f, 1.0f, 1.0f};
    constexpr Color4 TRIGGER_COLOR{0.95f, 0.65f, 0.02f, 1.0f};

    static Color4 color_of(const components::Collider& collider, const components::RigidBody* body) {
        if (collider.is_trigger)
            return TRIGGER_COLOR;
        if (!body || body->motion == MotionType::Static)
            return STILL_COLOR;
        return body->motion == MotionType::Dynamic ? FALLING_COLOR : CARRIED_COLOR;
    }

    void ColliderView::draw_part(const physics::ColliderDesc& part, const Matrix4& body, const bool is_exact,
                                 const Color4& color, const resources::ResourceManager& resources,
                                 rendering::DebugRenderer& debug) {
        const auto place = body * Matrix4::translate(part.position) * Matrix4::from_quaternion(part.rotation);
        const auto [position, rotation, scale] = place.decompose();
        switch (part.shape) {
            case ColliderShape::Box:
                debug.draw_box(position, part.half_extents, rotation, color);
                return;
            case ColliderShape::Sphere:
                debug.draw_sphere(position, part.radius, color, 24);
                return;
            case ColliderShape::Capsule:
                debug.draw_capsule(position, part.radius, part.half_height, rotation, color);
                return;
            case ColliderShape::Hull:
            case ColliderShape::Mesh:
                break;
        }
        const auto sized = place * Matrix4::scale(part.mesh_scale);
        if (is_exact) {
            debug.draw_mesh(part.mesh, sized, color);
            return;
        }
        const auto* mesh = resources.get(part.mesh);
        if (!mesh)
            return;
        auto [known, is_new] = m_hulls.try_emplace(part.mesh);
        auto& [shape, outline] = known->second;
        if (is_new) {
            shape = physics::hull_of(*mesh);
            outline = shape.outline();
        }
        const auto corner = [&](const u32 index) { return sized.transform_point(shape.vertices[index].position); };
        for (std::size_t i = 0; i + 2 < shape.indices.size(); i += 3)
            debug.draw_face(corner(shape.indices[i]), corner(shape.indices[i + 1]), corner(shape.indices[i + 2]),
                            color);
        for (std::size_t i = 0; i + 1 < outline.size(); i += 2)
            debug.draw_line(corner(outline[i]), corner(outline[i + 1]), color);
    }

    void ColliderView::draw(const ecs::Entity& entity, const resources::ResourceManager& resources,
                            rendering::DebugRenderer& debug) {
        if (const auto* controller = entity.get<components::CharacterController>()) {
            const f32 half = std::max(controller->height * 0.5f - controller->radius, 0.0f);
            const Vector3 middle{0.0f, controller->height * 0.5f, 0.0f};
            debug.draw_capsule(ecs::world_position(entity) + middle, controller->radius, half, Quaternion::identity(),
                               CARRIED_COLOR);
        }
        const auto* collider = entity.get<components::Collider>();
        if (!collider || !entity.has<components::Transform>())
            return;
        const auto owner = physics::body_above(entity);
        const auto* body = owner.get<components::RigidBody>();
        std::vector<physics::ColliderDesc> parts;
        physics::describe_collider(entity, owner, &meshes_shown_by, parts);
        const auto place =
            Matrix4::translate(ecs::world_position(owner)) * Matrix4::from_quaternion(ecs::world_rotation(owner));
        const bool is_exact = collider->shape == ColliderShape::Mesh && !collider->is_trigger &&
                              (!body || body->motion != MotionType::Dynamic);
        for (const auto& part : parts)
            draw_part(part, place, is_exact, color_of(*collider, body), resources, debug);
    }

    void ColliderView::draw_all(const ecs::World& world, const resources::ResourceManager& resources,
                                rendering::DebugRenderer& debug) {
        world.each<const components::Collider>(
            [&](const ecs::Entity& entity, const auto&) { draw(entity, resources, debug); });
        world.each<const components::CharacterController>([&](const ecs::Entity& entity, const auto&) {
            if (!entity.has<components::Collider>())
                draw(entity, resources, debug);
        });
    }
} // namespace star::runtime
