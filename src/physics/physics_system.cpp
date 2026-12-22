#include "star/physics/physics_system.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <vector>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/components/transform_interpolation.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"

namespace star::physics {
    PhysicsSystem::PhysicsSystem(const Vector3& gravity) : m_world(gravity) {}

    void PhysicsSystem::update(ecs::World& world, const f32 fixed_dt) {
        const auto& flecs_world = world.native();

        remove_orphans(flecs_world);
        create_bodies(flecs_world);
        push_transforms(flecs_world);
        m_world.step(fixed_dt);
        pull_transforms(flecs_world);
    }

    void PhysicsSystem::reset(ecs::World& world) {
        for (const auto& body : m_body_states | std::views::keys)
            m_world.remove_body(body);
        m_body_states.clear();

        auto& flecs_world = world.native();
        flecs_world.defer([&flecs_world] {
            flecs_world.each([](const flecs::entity e, components::RigidBody& rigid_body) {
                rigid_body.body = INVALID_BODY;
                e.remove<components::TransformInterpolation>();
            });
        });
    }

    std::optional<ecs::RaycastHit> PhysicsSystem::raycast(const ecs::World& world, const Ray& ray,
                                                          const f32 max_distance) const {
        const auto hit = m_world.raycast(ray, max_distance);
        const auto state = hit ? m_body_states.find(hit->body) : m_body_states.end();
        if (state == m_body_states.end())
            return std::nullopt;
        return ecs::RaycastHit{.entity = world.entity(state->second.entity),
                               .point = ray.at(hit->distance),
                               .normal = hit->normal,
                               .distance = hit->distance};
    }

    bool PhysicsSystem::owns_body(const u64 entity, const BodyHandle body) const {
        const auto it = m_body_states.find(body);
        return it != m_body_states.end() && it->second.entity == entity;
    }

    void PhysicsSystem::remove_orphans(const flecs::world& world) {
        std::erase_if(m_body_states, [&](const auto& entry) {
            const auto& [body, state] = entry;
            if (world.is_alive(state.entity)) {
                const flecs::entity entity{world, state.entity};
                const auto* rigid_body = entity.try_get<components::RigidBody>();
                if (rigid_body && rigid_body->body == body && entity.has<components::Collider>() &&
                    entity.has<components::Transform>())
                    return false;
            }
            m_world.remove_body(body);
            return true;
        });
    }

    void PhysicsSystem::create_bodies(const flecs::world& world) {
        world.each([this](const flecs::entity e, const components::Transform&, components::RigidBody& rigid_body,
                          const components::Collider& collider) {
            if (owns_body(e.id(), rigid_body.body))
                return;

            BodyDesc desc;
            desc.shape = collider.shape;
            desc.half_extents = collider.half_extents;
            desc.radius = collider.radius;
            desc.half_height = collider.half_height;
            desc.position = ecs::world_position(e);
            desc.rotation = ecs::world_rotation(e);
            desc.motion = rigid_body.motion;
            desc.friction = rigid_body.friction;
            desc.restitution = rigid_body.restitution;

            rigid_body.body = m_world.create_body(desc);
            m_body_states[rigid_body.body] = {e.id(), desc.position, desc.rotation};
        });
    }

    void PhysicsSystem::push_transforms(const flecs::world& world) {
        const auto moved = [](const Vector3& position, const Quaternion& rotation, const BodyState& state) {
            return (position - state.position).length_squared() > 1e-6f ||
                   std::abs(rotation.dot(state.rotation)) < 0.99999f;
        };

        for (auto& [body, state] : m_body_states) {
            const flecs::entity entity{world, state.entity};
            const Vector3 position = ecs::world_position(entity);
            const Quaternion rotation = ecs::world_rotation(entity);
            if (!moved(position, rotation, state))
                continue;

            m_world.set_body_transform(body, position, rotation);
            m_world.set_linear_velocity(body, Vector3{0.0f, 0.0f, 0.0f});
            state.position = position;
            state.rotation = rotation;
        }
    }

    void PhysicsSystem::pull_transforms(const flecs::world& world) {
        struct Moved {
            flecs::entity entity;
            i32 depth;
            Vector3 position;
            Quaternion rotation;
        };

        std::vector<Moved> moved;
        for (auto& [body, state] : m_body_states) {
            const flecs::entity entity{world, state.entity};
            if (entity.try_get<components::RigidBody>()->motion != MotionType::Dynamic ||
                !m_world.body_transform(body, state.position, state.rotation))
                continue;
            moved.push_back({entity, entity.depth(flecs::ChildOf), state.position, state.rotation});
        }
        std::ranges::sort(moved, {}, &Moved::depth);

        for (const auto& [entity, depth, position, rotation] : moved) {
            const auto previous = *entity.try_get<components::Transform>();
            entity.set(components::TransformInterpolation{previous.position, previous.rotation, previous.scale});

            const flecs::entity parent = entity.parent();
            auto* transform = entity.try_get_mut<components::Transform>();
            transform->position = parent.is_valid() ? ecs::world_to_local(parent, position) : position;
            transform->rotation = parent.is_valid() ? ecs::world_rotation(parent).inverse() * rotation : rotation;
        }
    }

    void PhysicsSystem::apply_impulse(const BodyHandle body, const Vector3& impulse) const {
        m_world.apply_impulse(body, impulse);
    }

    void PhysicsSystem::set_linear_velocity(const BodyHandle body, const Vector3& velocity) const {
        m_world.set_linear_velocity(body, velocity);
    }

    Vector3 PhysicsSystem::linear_velocity(const BodyHandle body) const {
        return m_world.linear_velocity(body);
    }
} // namespace star::physics
