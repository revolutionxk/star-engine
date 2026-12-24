#include "star/physics/character_motion.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/water.hpp"
#include "star/physics/water_waves.hpp"

namespace star::physics {
    constexpr f32 LEAVING_THE_GROUND = 0.1f;
    constexpr f32 STOPPED_BY_A_CEILING = 0.5f;
    constexpr f32 GRACE = 0.1f;
    constexpr f32 BLOCKED = 0.3f;
    constexpr f32 SWIMS_FROM = 0.6f;
    constexpr f32 FLOATS_AT = 0.86f;
    constexpr f32 SWIMMING_SPEED = 0.7f;
    constexpr f32 WADING_LOSS = 0.5f;
    constexpr f32 WATER_CONTROL = 0.25f;
    constexpr f32 WATER_BRAKE = 1.8f;

    static CharacterDesc describe(const components::CharacterController& controller) {
        return {.radius = controller.radius,
                .height = controller.height,
                .max_slope = controller.max_slope,
                .mass = controller.mass,
                .strength = controller.strength,
                .layer = controller.layer};
    }

    static Vector3 flat(const Vector3& v) {
        return {v.x, 0.0f, v.z};
    }

    static Vector3 along(const Vector3& normal, const Vector3& way) {
        return {way.x, -(normal.x * way.x + normal.z * way.z) / std::max(normal.y, 0.1f), way.z};
    }

    static Vector3 resized(const Vector3& way, const f32 length) {
        const f32 now = way.length();
        return now > 1e-5f ? way * (length / now) : way;
    }

    static Vector3 towards(const Vector3& from, const Vector3& to, const f32 most) {
        const Vector3 way = to - from;
        const f32 length = way.length();
        return length <= most || length <= 0.0f ? to : from + way * (most / length);
    }

    static bool is_exactly(const Vector3& a, const Vector3& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    }

    void CharacterMotion::sync(const ecs::World& world) {
        std::erase_if(m_states, [&](const auto& entry) {
            const auto& [id, state] = entry;
            if (world.is_alive(id))
                if (const ecs::Entity entity = world.entity(id);
                    entity.has<components::CharacterController>() && entity.has<components::Transform>())
                    return false;
            m_world.remove_character(state.handle);
            return true;
        });
        world.each<const components::CharacterController, const components::Transform>(
            [&](const ecs::Entity& entity, const auto& controller, const auto&) {
                const auto wanted = describe(controller);
                auto& state = m_states[entity.id()];
                if (state.handle == NO_CHARACTER) {
                    const auto place = ecs::world_position(entity);
                    state = {.handle = m_world.create_character(wanted, place, entity.id()),
                             .made_from = wanted,
                             .previous = place,
                             .current = place,
                             .shown = place};
                } else if (wanted != state.made_from && m_world.reshape_character(state.handle, wanted)) {
                    state.made_from = wanted;
                }
            });
    }

    static f32 submerged_at(const ecs::World& world, const Vector3& feet, const f32 height) {
        f32 deepest = 0.0f;
        world.each<const components::Water>([&](const ecs::Entity& entity, const components::Water& water) {
            const Vector3 center = ecs::world_position(entity);
            if (!water.enabled || !water.floats || std::abs(feet.x - center.x) > water.size.x * 0.5f ||
                std::abs(feet.z - center.z) > water.size.y * 0.5f || feet.y + height < center.y - water.depth)
                return;
            const f32 level = center.y + WaterWaves{water}.height_at({feet.x, feet.z}, water.clock);
            deepest = std::max(deepest, (level - feet.y) / height);
        });
        return std::min(deepest, 1.0f);
    }

    static Vector3 swimming(const components::CharacterController& controller, const Vector3& pull, const f32 dt) {
        const Vector3 wanted = controller.walk * SWIMMING_SPEED;
        const f32 change = controller.acceleration * WATER_CONTROL * dt;
        Vector3 velocity = towards(flat(controller.velocity), flat(wanted), change);
        velocity.y = controller.velocity.y - pull.y * (controller.submerged / FLOATS_AT - 1.0f) * dt;
        velocity.y *= std::exp(-WATER_BRAKE * dt);
        if (std::abs(wanted.y) > 0.01f)
            velocity.y += std::clamp(wanted.y - velocity.y, -change, change);
        return velocity;
    }

    void CharacterMotion::accept_moves(const ecs::World& world) {
        for (auto& [id, state] : m_states) {
            if (!world.is_alive(id))
                continue;
            const auto place = ecs::world_position(world.entity(id));
            if (is_exactly(place, state.shown))
                continue;
            state.previous = state.current = state.shown = place;
            m_world.place_character(state.handle, place);
        }
    }

    void CharacterMotion::move(State& state, components::CharacterController& controller, const Vector3& gravity,
                               const f32 dt) {
        const auto before = m_world.character_place(state.handle);
        const bool was_pushed = !is_exactly(controller.velocity, state.velocity);
        const Vector3 relative = controller.velocity - before.ground_velocity;
        const bool is_grounded = before.is_on_ground && relative.y < LEAVING_THE_GROUND;
        const bool swims = controller.submerged > SWIMS_FROM;
        const Vector3 pull = swims ? Vector3{} : gravity * controller.gravity;
        const Vector3 wanted = flat(controller.walk) * (1.0f - WADING_LOSS * controller.submerged);

        Vector3 velocity;
        if (swims) {
            velocity = swimming(controller, gravity * controller.gravity, dt);
        } else if (is_grounded) {
            const auto& normal = before.ground_normal;
            const Vector3 start = was_pushed ? flat(relative) : state.run;
            state.run = towards(start, wanted, controller.acceleration * dt);
            velocity = before.ground_velocity + resized(along(normal, state.run), state.run.length()) +
                       normal * (std::min(pull.dot(normal), 0.0f) * dt);
        } else {
            const f32 change = controller.acceleration * controller.air_control * dt;
            velocity = towards(flat(controller.velocity), wanted, change) + pull * (dt * 0.5f);
            velocity.y += controller.velocity.y;
        }

        const auto after = m_world.move_character(
            state.handle, {.velocity = velocity, .gravity = pull, .step_height = controller.step_height, .dt = dt});
        state.previous = state.current;
        state.current = after.position;

        const Vector3 moved = (state.current - state.previous) / dt;
        f32 rise = velocity.y + pull.y * (dt * 0.5f);
        if (after.is_on_ground)
            rise = after.ground_velocity.y;
        else if (velocity.y > 0.0f && moved.y < velocity.y * STOPPED_BY_A_CEILING)
            rise = 0.0f;
        const bool is_leaving = rise - after.ground_velocity.y > LEAVING_THE_GROUND;
        state.seconds_in_the_air = after.is_on_ground ? 0.0f : state.seconds_in_the_air + dt;
        controller.is_on_ground =
            after.is_on_ground || (controller.is_on_ground && !is_leaving && state.seconds_in_the_air < GRACE);
        controller.ground_normal = after.ground_normal;
        controller.velocity = {moved.x, rise, moved.z};

        const Vector3 ran = flat(moved - after.ground_velocity);
        const f32 kept = state.run.length_squared() > 0.0f ? ran.dot(state.run) / state.run.length_squared() : 1.0f;
        if (swims || !is_grounded || !after.is_on_ground || kept < BLOCKED)
            state.run = ran;
        state.velocity = controller.velocity;
    }

    void CharacterMotion::update(const ecs::World& world, const Vector3& gravity, const f32 dt) {
        sync(world);
        accept_moves(world);
        for (auto& [id, state] : m_states) {
            auto& controller = *world.entity(id).get_mut<components::CharacterController>();
            controller.submerged = submerged_at(world, state.current, controller.height);
            move(state, controller, gravity, dt);
        }
    }

    void CharacterMotion::blend(const ecs::World& world, const f32 alpha) {
        accept_moves(world);
        for (auto& [id, state] : m_states) {
            if (!world.is_alive(id))
                continue;
            const auto entity = world.entity(id);
            const Vector3 place = state.previous.lerp(state.current, alpha);
            if (is_exactly(place, state.shown))
                continue;
            const auto parent = entity.parent();
            entity.get_mut<components::Transform>()->position =
                parent.is_valid() ? ecs::world_to_local(parent, place) : place;
            state.shown = ecs::world_position(entity);
        }
    }

    void CharacterMotion::reset() {
        for (const auto& state : m_states | std::views::values)
            m_world.remove_character(state.handle);
        m_states.clear();
    }
} // namespace star::physics
