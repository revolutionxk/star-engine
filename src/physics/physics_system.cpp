#include "star/physics/physics_system.hpp"

#include <algorithm>
#include <ranges>
#include <vector>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"

namespace star::physics {
    PhysicsSystem::PhysicsSystem(const Vector3& gravity) : m_gravity(gravity), m_world(gravity) {}

    static BodyDesc describe_body(const components::RigidBody& rigid_body, const components::Collider& collider) {
        return {
            .shape = collider.shape,
            .half_extents = collider.half_extents,
            .radius = collider.radius,
            .half_height = collider.half_height,
            .motion = rigid_body.motion,
            .friction = rigid_body.friction,
            .restitution = rigid_body.restitution,
            .locks_rotation = rigid_body.locks_rotation,
            .is_trigger = collider.is_trigger,
        };
    }

    PhysicsSystem::Pose PhysicsSystem::Pose::of(const flecs::entity& entity) {
        return {ecs::world_position(entity), ecs::world_rotation(entity)};
    }

    bool PhysicsSystem::Pose::is_exactly(const Pose& other) const noexcept {
        return position.x == other.position.x && position.y == other.position.y && position.z == other.position.z &&
               rotation.x == other.rotation.x && rotation.y == other.rotation.y && rotation.z == other.rotation.z &&
               rotation.w == other.rotation.w;
    }

    void PhysicsSystem::update(ecs::World& world, const f32 fixed_dt) {
        const auto& flecs_world = world.native();
        sync_bodies(flecs_world);
        accept_moves(flecs_world, true);
        for (const auto& [body, state] : m_body_states)
            if (state.made_from.motion == MotionType::Kinematic)
                m_world.carry_body(body, state.current.position, state.current.rotation, fixed_dt);

        m_characters.update(world, m_gravity, fixed_dt);
        m_world.step(fixed_dt);

        for (auto& [body, state] : m_body_states) {
            if (state.made_from.motion != MotionType::Dynamic)
                continue;
            state.previous = state.current;
            (void)m_world.body_transform(body, state.current.position, state.current.rotation);
        }
        show(flecs_world, 1.0f);
        m_characters.blend(world, 1.0f);
    }

    void PhysicsSystem::settle(ecs::World& world) {
        sync_bodies(world.native());
        m_characters.sync(world);
        blend(world, 1.0f);
    }

    void PhysicsSystem::blend(ecs::World& world, const f32 alpha) {
        accept_moves(world.native(), false);
        show(world.native(), alpha);
        m_characters.blend(world, alpha);
    }

    void PhysicsSystem::reset(ecs::World& world) {
        for (const auto& body : m_body_states | std::views::keys)
            m_world.remove_body(body);
        m_body_states.clear();
        m_characters.reset();
        m_world.forget_contacts();
        world.native().each([](components::RigidBody& rigid_body) { rigid_body.body = INVALID_BODY; });
    }

    BodyHandle PhysicsSystem::body_of(const ecs::Entity& entity) {
        const auto* rigid_body = entity.is_valid() ? entity.get<components::RigidBody>() : nullptr;
        if (!rigid_body || !entity.has<components::Collider>() || !entity.has<components::Transform>())
            return INVALID_BODY;
        if (!owns_body(entity.id(), rigid_body->body))
            create_body(entity.native());
        return rigid_body->body;
    }

    std::optional<ecs::RaycastHit> PhysicsSystem::raycast(const ecs::World& world, const Ray& ray,
                                                          const f32 max_distance, const ecs::Entity& ignored) const {
        const auto* own = ignored.is_valid() ? ignored.get<components::RigidBody>() : nullptr;
        const auto hit = m_world.raycast(ray, max_distance,
                                         own                  ? own->body
                                         : ignored.is_valid() ? m_characters.body_of(ignored.id())
                                                              : INVALID_BODY);
        if (!hit || !world.is_alive(hit->owner))
            return std::nullopt;
        return ecs::RaycastHit{.entity = world.entity(hit->owner),
                               .point = ray.at(hit->distance),
                               .normal = hit->normal,
                               .distance = hit->distance};
    }

    bool PhysicsSystem::owns_body(const u64 entity, const BodyHandle body) const {
        const auto it = m_body_states.find(body);
        return it != m_body_states.end() && it->second.entity == entity;
    }

    void PhysicsSystem::sync_bodies(const flecs::world& world) {
        std::vector<flecs::entity> changed;
        std::erase_if(m_body_states, [&](const auto& entry) {
            const auto& [body, state] = entry;
            if (world.is_alive(state.entity)) {
                const flecs::entity entity{world, state.entity};
                const auto* rigid_body = entity.try_get<components::RigidBody>();
                const auto* collider = entity.try_get<components::Collider>();
                if (rigid_body && rigid_body->body == body && collider && entity.has<components::Transform>()) {
                    if (describe_body(*rigid_body, *collider) != state.made_from)
                        changed.push_back(entity);
                    return false;
                }
            }
            m_world.remove_body(body);
            return true;
        });

        for (const auto& entity : changed) {
            const auto old = entity.try_get<components::RigidBody>()->body;
            const auto velocity = m_world.linear_velocity(old);
            const auto spin = m_world.angular_velocity(old);
            m_world.remove_body(old);
            m_body_states.erase(old);
            create_body(entity);
            const auto fresh = entity.try_get<components::RigidBody>()->body;
            m_world.set_linear_velocity(fresh, velocity);
            m_world.set_angular_velocity(fresh, spin);
        }

        world.each([this](const flecs::entity entity, const components::Transform&,
                          const components::RigidBody& rigid_body, const components::Collider&) {
            if (!owns_body(entity.id(), rigid_body.body))
                create_body(entity);
        });
    }

    void PhysicsSystem::create_body(const flecs::entity& entity) {
        auto& rigid_body = *entity.try_get_mut<components::RigidBody>();
        const auto made_from = describe_body(rigid_body, *entity.try_get<components::Collider>());
        const auto pose = Pose::of(entity);
        auto desc = made_from;
        desc.position = pose.position;
        desc.rotation = pose.rotation;
        desc.owner = entity.id();
        rigid_body.body = m_world.create_body(desc);
        m_body_states[rigid_body.body] = {
            .entity = entity.id(), .made_from = made_from, .previous = pose, .current = pose, .shown = pose};
    }

    void PhysicsSystem::accept_moves(const flecs::world& world, const bool are_smooth) {
        for (auto& [body, state] : m_body_states) {
            if (!world.is_alive(state.entity))
                continue;
            const auto pose = Pose::of(flecs::entity{world, state.entity});
            const bool is_kinematic = state.made_from.motion == MotionType::Kinematic;
            if (are_smooth && is_kinematic)
                state.previous = state.current;
            if (pose.is_exactly(state.shown))
                continue;
            if (!are_smooth || !is_kinematic)
                state.previous = pose;
            state.current = state.shown = pose;
            if (!is_kinematic)
                m_world.set_body_transform(body, pose.position, pose.rotation);
        }
    }

    void PhysicsSystem::show(const flecs::world& world, const f32 alpha) {
        struct Moving {
            flecs::entity entity;
            i32 depth;
            BodyState* state;
        };

        std::vector<Moving> moving;
        for (auto& state : m_body_states | std::views::values) {
            const flecs::entity entity{world, state.entity};
            if (state.made_from.motion != MotionType::Static && world.is_alive(state.entity) &&
                entity.has<components::Transform>())
                moving.push_back({entity, entity.depth(flecs::ChildOf), &state});
        }
        std::ranges::sort(moving, {}, &Moving::depth);

        for (const auto& [entity, depth, state] : moving) {
            const bool has_moved = !state->previous.is_exactly(state->current);
            const Pose pose = alpha < 1.0f && has_moved
                                  ? Pose{state->previous.position.lerp(state->current.position, alpha),
                                         state->previous.rotation.slerp(state->current.rotation, alpha)}
                                  : state->current;
            state->shown = Pose::of(entity);
            if (state->shown.is_exactly(pose))
                continue;
            const flecs::entity parent = entity.parent();
            auto* transform = entity.try_get_mut<components::Transform>();
            transform->position = parent.is_valid() ? ecs::world_to_local(parent, pose.position) : pose.position;
            transform->rotation =
                parent.is_valid() ? ecs::world_rotation(parent).inverse() * pose.rotation : pose.rotation;
            state->shown = Pose::of(entity);
        }
    }
} // namespace star::physics
