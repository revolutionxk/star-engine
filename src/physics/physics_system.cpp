#include "star/physics/physics_system.hpp"

#include <algorithm>
#include <ranges>
#include <tuple>
#include <utility>

#include "star/core/logger.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/physics/components/vehicle.hpp"
#include "star/physics/components/water.hpp"
#include "star/physics/water_waves.hpp"

namespace star::physics {
    PhysicsSystem::PhysicsSystem(const Vector3& gravity) : m_gravity(gravity), m_world(gravity) {}

    PhysicsSystem::Pose PhysicsSystem::Pose::of(const ecs::Entity& entity) {
        return {ecs::world_position(entity), ecs::world_rotation(entity).normalized()};
    }

    bool PhysicsSystem::Pose::is_exactly(const Pose& other) const noexcept {
        return position.x == other.position.x && position.y == other.position.y && position.z == other.position.z &&
               rotation.x == other.rotation.x && rotation.y == other.rotation.y && rotation.z == other.rotation.z &&
               rotation.w == other.rotation.w;
    }

    void PhysicsSystem::take_meshes_from(const resources::ResourceManager& resources, MeshFinder find_meshes) {
        m_world.take_meshes_from(resources);
        m_world.forget_unused_meshes();
        m_ragdolls.take_meshes_from(resources, find_meshes);
        m_find_meshes = std::move(find_meshes);
    }

    void PhysicsSystem::take_grounds_from(GroundFinder find_grounds) {
        m_find_grounds = std::move(find_grounds);
    }

    void PhysicsSystem::update(ecs::World& world, const f32 fixed_dt) {
        sync_bodies(world);
        sync_joints(world);
        accept_moves(world, true);
        follow_entities(world, fixed_dt);
        for (const auto& state : m_bodies | std::views::values)
            if (state.made_from.motion == MotionType::Kinematic)
                m_world.carry_body(state.body, state.current.position, state.current.rotation, fixed_dt);

        m_characters.update(world, m_gravity, fixed_dt);
        m_ragdolls.act(fixed_dt);
        m_vehicles.drive(world);
        move_waters(world, fixed_dt);
        m_world.step(fixed_dt);
        m_joints.read(world, fixed_dt);
        m_vehicles.read(world);
        m_ragdolls.remember();

        for (auto& state : m_bodies | std::views::values) {
            if (state.made_from.motion != MotionType::Dynamic)
                continue;
            state.previous = state.current;
            (void)m_world.body_transform(state.body, state.current.position, state.current.rotation);
        }
        show(world, 1.0f);
        m_vehicles.show(world, 1.0f);
        m_characters.blend(world, 1.0f);
    }

    void PhysicsSystem::move_waters(ecs::World& world, const f32 dt) {
        m_last_step = dt;
        world.each<components::Water>([&](const ecs::Entity& entity, components::Water& water) {
            water.clock += dt;
            water.shown_clock = water.clock;
            if (!water.enabled || !water.floats)
                return;
            const WaterWaves waves{water};
            const Vector3 place = ecs::world_position(entity);
            const Vector3 half{water.size.x * 0.5f, 0.0f, water.size.y * 0.5f};
            m_world.float_bodies({.bounds = {place - half - Vector3{0.0f, water.depth, 0.0f},
                                             place + half + Vector3{0.0f, waves.highest(), 0.0f}},
                                  .density = water.density,
                                  .drag = water.drag,
                                  .flow = {water.flow.x, 0.0f, water.flow.y},
                                  .surface_at =
                                      [&](const Vector3& at) {
                                          const Vector2 spot{at.x, at.z};
                                          return FluidSurface{
                                              {at.x, place.y + waves.height_at(spot, water.clock), at.z},
                                              waves.normal_at(spot, water.clock)};
                                      }},
                                 dt);
        });
    }

    void PhysicsSystem::settle(ecs::World& world) {
        sync_bodies(world);
        sync_joints(world);
        m_characters.sync(world);
        blend(world, 1.0f);
    }

    void PhysicsSystem::track(const ecs::World& world) {
        sync_bodies(world);
        accept_moves(world, false);
        follow_entities(world, 0.0f);
    }

    void PhysicsSystem::blend(ecs::World& world, const f32 alpha) {
        accept_moves(world, false);
        show(world, alpha);
        m_vehicles.show(world, alpha);
        m_characters.blend(world, alpha);
        world.each<components::Water>([&](const ecs::Entity&, components::Water& water) {
            water.shown_clock = std::max(water.clock - m_last_step * (1.0f - alpha), 0.0f);
        });
    }

    void PhysicsSystem::reset() {
        m_joints.reset();
        m_vehicles.reset();
        m_ragdolls.reset();
        for (const auto& state : m_bodies | std::views::values)
            m_world.remove_body(state.body);
        m_bodies.clear();
        m_characters.reset();
        m_world.forget_contacts();
    }

    static void collect(const ecs::Entity& entity, const auto& add) {
        if (entity.has<components::Collider>() && entity.has<components::Transform>())
            add(entity);
        for (const auto& child : entity.children())
            if (!child.has<components::RigidBody>())
                collect(child, add);
    }

    BodyHandle PhysicsSystem::body_of(const ecs::Entity& entity) {
        if (!entity.is_valid() || !entity.has<components::RigidBody>() || !entity.has<components::Transform>())
            return INVALID_BODY;
        if (const auto known = m_bodies.find({entity.id()}); known != m_bodies.end())
            return known->second.body;

        std::vector<Part> solids;
        std::vector<Part> triggers;
        collect(entity, [&](const ecs::Entity& found) {
            const bool is_trigger = found.get<components::Collider>()->is_trigger;
            (is_trigger ? triggers : solids).push_back({entity.id(), is_trigger, found});
        });
        const auto& parts = solids.empty() ? triggers : solids;
        if (parts.empty())
            return INVALID_BODY;
        keep_body({entity.id()}, entity, parts);
        return m_bodies.at({entity.id()}).body;
    }

    static QueryFilter filter_of(const QueryOptions& options) {
        return {.layers = options.layers,
                .ignored_group = options.ignored.is_valid() ? group_above(options.ignored).id() : 0};
    }

    static std::optional<ecs::RaycastHit> hit_in(const ecs::World& world, const std::optional<BodyHit>& hit) {
        if (!hit || !world.is_alive(hit->owner))
            return std::nullopt;
        return ecs::RaycastHit{
            .entity = world.entity(hit->owner), .point = hit->point, .normal = hit->normal, .distance = hit->distance};
    }

    std::optional<ecs::RaycastHit> PhysicsSystem::raycast(const ecs::World& world, const Ray& ray,
                                                          const f32 max_distance, const QueryOptions& options) const {
        return hit_in(world, m_world.raycast(ray, max_distance, filter_of(options)));
    }

    std::optional<ecs::RaycastHit> PhysicsSystem::sweep(const ecs::World& world, const ColliderDesc& volume,
                                                        const Vector3& way, const QueryOptions& options) const {
        return hit_in(world, m_world.sweep(volume, way, filter_of(options)));
    }

    std::vector<ecs::Entity> PhysicsSystem::overlap(const ecs::World& world, const ColliderDesc& volume,
                                                    const QueryOptions& options) const {
        std::vector<ecs::Entity> found;
        for (const u64 owner : m_world.overlap(volume, filter_of(options)))
            if (world.is_alive(owner))
                found.push_back(world.entity(owner));
        return found;
    }

    void PhysicsSystem::sync_bodies(const ecs::World& world) {
        m_parts.clear();
        world.each<const components::Collider, const components::Transform>(
            [this](const ecs::Entity& entity, const components::Collider& collider, const auto&) {
                m_parts.push_back({body_above(entity).id(), collider.is_trigger, entity});
            });
        std::ranges::sort(m_parts, {},
                          [](const Part& part) { return std::tuple{part.owner, part.is_trigger, part.collider.id()}; });

        for (auto& state : m_bodies | std::views::values)
            state.is_present = false;
        for (std::size_t begin = 0; begin < m_parts.size();) {
            const std::span rest{m_parts.begin() + static_cast<std::ptrdiff_t>(begin), m_parts.end()};
            const auto is_same = [&rest](const Part& part) { return part.owner == rest.front().owner; };
            const auto all =
                rest.first(static_cast<std::size_t>(std::ranges::find_if_not(rest, is_same) - rest.begin()));
            const auto solids = static_cast<std::size_t>(std::ranges::find(all, true, &Part::is_trigger) - all.begin());
            const auto owner = world.entity(all.front().owner);
            keep_body({owner.id()}, owner, solids > 0 ? all.first(solids) : all);
            if (solids > 0)
                for (std::size_t i = solids; i < all.size(); ++i)
                    keep_body({all[i].collider.id(), Share::Trigger}, all[i].collider, all.subspan(i, 1));
            begin += all.size();
        }
        std::vector<PlacedGround> grounds;
        if (m_find_grounds)
            m_find_grounds(grounds);
        for (const auto& [entity, shapes, layer, is_scattered] : grounds) {
            const auto [entry, is_new] =
                m_bodies.try_emplace(BodyKey{entity.id(), is_scattered ? Share::Scattered : Share::Ground});
            auto& state = entry->second;
            state.is_present = state.follows_entity = true;
            const bool is_same = state.ground == shapes || (state.ground && *state.ground == *shapes);
            state.ground = shapes;
            if (!is_new && is_same && state.made_from.layer == layer)
                continue;
            m_world.remove_body(state.body);
            const Pose pose{ecs::world_position(entity)};
            state.made_from = {.colliders = *shapes,
                               .motion = MotionType::Static,
                               .layer = layer,
                               .owner = entity.id(),
                               .group = entity.id()};
            state.previous = state.current = state.shown = pose;
            make_body(state, entity, pose);
        }
        std::erase_if(m_bodies, [this](const auto& entry) {
            if (!entry.second.is_present)
                m_world.remove_body(entry.second.body);
            return !entry.second.is_present;
        });
    }

    BodyHandle PhysicsSystem::own_body_of(const ecs::Entity& entity) const {
        const auto known = m_bodies.find({entity.id()});
        return known != m_bodies.end() ? known->second.body : INVALID_BODY;
    }

    void PhysicsSystem::sync_joints(ecs::World& world) {
        const auto find_body = [this](const ecs::Entity& entity) { return own_body_of(entity); };
        m_joints.sync(world, find_body);
        m_vehicles.sync(world, find_body);
    }

    void PhysicsSystem::keep_body(const BodyKey& key, const ecs::Entity& owner, const std::span<const Part> parts) {
        const auto [entry, is_new] = m_bodies.try_emplace(key);
        auto& state = entry->second;
        const auto* rigid_body = key.share == Share::Trigger ? nullptr : owner.get<components::RigidBody>();
        const bool is_trigger = parts.front().is_trigger;
        state.is_present = true;
        state.follows_entity = !rigid_body;

        m_wanted.colliders.clear();
        for (const auto& part : parts)
            describe_collider(part.collider, owner, m_find_meshes, m_wanted.colliders);
        const bool is_carried = key.share == Share::Trigger || (state.has_moved && !is_trigger);
        m_wanted.motion = rigid_body ? rigid_body->motion : is_carried ? MotionType::Kinematic : MotionType::Static;
        m_wanted.locks_rotation = rigid_body && rigid_body->locks_rotation;
        m_wanted.mass = rigid_body ? rigid_body->mass : 0.0f;
        const auto* vehicle = key.share == Share::Whole ? owner.get<components::Vehicle>() : nullptr;
        m_wanted.low_weight = vehicle ? vehicle->low_weight : 0.0f;
        m_wanted.is_trigger = is_trigger;
        m_wanted.layer = parts.front().collider.get<components::Collider>()->layer;
        m_wanted.owner = owner.id();
        m_wanted.group = group_above(owner).id();

        if (is_new) {
            state.made_from = m_wanted;
            const auto pose = Pose::of(owner);
            state.previous = state.current = state.shown = pose;
            make_body(state, owner, pose);
            return;
        }
        if (m_wanted == state.made_from)
            return;
        const auto velocity = m_world.linear_velocity(state.body);
        const auto spin = m_world.angular_velocity(state.body);
        m_world.remove_body(state.body);
        state.made_from = m_wanted;
        make_body(state, owner, state.current);
        if (m_wanted.motion == MotionType::Dynamic) {
            m_world.set_linear_velocity(state.body, velocity);
            m_world.set_angular_velocity(state.body, spin);
        }
    }

    void PhysicsSystem::make_body(BodyState& state, const ecs::Entity& owner, const Pose& pose) const {
        auto desc = state.made_from;
        desc.position = pose.position;
        desc.rotation = pose.rotation;
        state.body = m_world.create_body(desc);
        if (state.body == INVALID_BODY)
            STAR_LOG_WARN(LogCategory::Physics, "'{}' collides with nothing, its collider has no mesh", owner.name());
    }

    void PhysicsSystem::follow_entities(const ecs::World& world, const f32 dt) {
        for (auto& [key, state] : m_bodies) {
            if (!state.follows_entity)
                continue;
            auto pose = Pose::of(world.entity(key.entity));
            if (state.ground)
                pose.rotation = Quaternion::identity();
            if (pose.is_exactly(state.current))
                continue;
            state.previous = state.current;
            state.current = state.shown = pose;
            if (state.made_from.motion == MotionType::Static) {
                state.has_moved = true;
                m_world.set_body_transform(state.body, pose.position, pose.rotation);
            }
        }
    }

    void PhysicsSystem::accept_moves(const ecs::World& world, const bool are_smooth) {
        for (auto& [key, state] : m_bodies) {
            if (state.follows_entity || !world.is_alive(key.entity))
                continue;
            const auto pose = Pose::of(world.entity(key.entity));
            const bool is_kinematic = state.made_from.motion == MotionType::Kinematic;
            if (are_smooth && is_kinematic)
                state.previous = state.current;
            if (pose.is_exactly(state.shown))
                continue;
            if (!are_smooth || !is_kinematic)
                state.previous = pose;
            state.current = state.shown = pose;
            if (!is_kinematic)
                m_world.set_body_transform(state.body, pose.position, pose.rotation);
        }
    }

    void PhysicsSystem::show(const ecs::World& world, const f32 alpha) {
        struct Moving {
            ecs::Entity entity;
            i32 depth;
            BodyState* state;
        };

        std::vector<Moving> moving;
        for (auto& [key, state] : m_bodies) {
            if (state.follows_entity || state.made_from.motion == MotionType::Static || !world.is_alive(key.entity))
                continue;
            if (const auto entity = world.entity(key.entity); entity.has<components::Transform>())
                moving.push_back({entity, entity.native().depth(flecs::ChildOf), &state});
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
            const auto parent = entity.parent();
            auto* transform = entity.get_mut<components::Transform>();
            transform->position = parent.is_valid() ? ecs::world_to_local(parent, pose.position) : pose.position;
            transform->rotation =
                parent.is_valid() ? ecs::world_rotation(parent).inverse() * pose.rotation : pose.rotation;
            state->shown = Pose::of(entity);
        }
    }
} // namespace star::physics
