#include "star/physics/joint_keeper.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

#include "star/ecs/entity_path.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/body_shape.hpp"
#include "star/physics/components/joint.hpp"

namespace star::physics {
    static ecs::Entity root_above(ecs::Entity entity) {
        while (entity.parent().is_valid())
            entity = entity.parent();
        return entity;
    }

    static Vector3 across(const Vector3& axis) {
        const Vector3 aside = std::abs(axis.y) < 0.99f ? Vector3::up() : Vector3::right();
        return axis.cross(aside).normalized();
    }

    static bool turns(const JointKind kind) {
        return kind == JointKind::Hinge || kind == JointKind::Ball;
    }

    static JointDrive drive_of(const components::Joint& joint) {
        const bool is_slider = joint.kind == JointKind::Slider;
        return {.motor = joint.motor,
                .goal = is_slider ? joint.goal : radians(joint.goal),
                .strength = std::max(joint.motor_strength, 0.0f),
                .friction = std::max(joint.friction, 0.0f)};
    }

    static JointFrame frame_in(const PhysicsWorld& bodies, const BodyHandle body, const Vector3& anchor,
                               const Vector3& axis, const Vector3& side) {
        Vector3 position;
        Quaternion rotation;
        if (!bodies.body_transform(body, position, rotation))
            return {anchor, axis, side};
        const auto back = rotation.inverse();
        return {back * (anchor - position), back * axis, back * side};
    }

    void JointKeeper::hold(const ecs::Entity& entity, const FindBody& find_body) {
        const auto& joint = *entity.get<components::Joint>();
        const auto other_entity =
            joint.other.empty() ? ecs::Entity{} : ecs::find_by_path(root_above(entity), entity, joint.other);
        const auto body = find_body(body_above(entity));
        const auto other = other_entity.is_valid() ? find_body(body_above(other_entity)) : INVALID_BODY;
        const bool is_missing = !joint.other.empty() && !other_entity.is_valid();
        const auto [entry, is_new] = m_held.try_emplace(entity.id());
        auto& held = entry->second;
        held.is_present = true;
        if (joint.is_broken || body == INVALID_BODY || body == other || is_missing) {
            m_bodies.remove_joint(std::exchange(held.joint, NO_JOINT));
            held.body = INVALID_BODY;
            return;
        }

        const u64 other_id = other_entity.is_valid() ? other_entity.id() : 0;
        const bool is_moved = held.other_entity != other_id || held.anchor != joint.anchor || held.axis != joint.axis;
        auto wanted = held.made_from;
        if (is_new || is_moved || held.body == INVALID_BODY) {
            const auto anchor = ecs::world_matrix(entity).transform_point(joint.anchor);
            const auto rotated = ecs::world_rotation(entity) * joint.axis;
            const auto axis = rotated.length() > 1e-4f ? rotated.normalized() : Vector3::up();
            const auto side = across(axis);
            const bool is_line = joint.kind == JointKind::Spring || joint.kind == JointKind::Rope;
            const auto far_end = is_line && other_entity.is_valid() ? ecs::world_position(other_entity) : anchor;
            wanted.on_body = frame_in(m_bodies, body, anchor, axis, side);
            wanted.on_other = frame_in(m_bodies, other, far_end, axis, side);
            held.length = far_end.distance_to(anchor);
            held.other_entity = other_id;
            held.anchor = joint.anchor;
            held.axis = joint.axis;
        }
        const f32 unit = turns(joint.kind) ? radians(1.0f) : 1.0f;
        wanted.kind = joint.kind;
        wanted.has_limits = joint.has_limits;
        wanted.lowest = joint.lowest * unit;
        wanted.highest = joint.highest * unit;
        wanted.swing = radians(joint.swing);
        wanted.length = joint.length > 0.0f ? joint.length : held.length;
        wanted.bounce = std::max(joint.bounce, 0.01f);
        wanted.damping = std::max(joint.damping, 0.0f);
        wanted.collides = joint.collides;
        wanted.drive = held.made_from.drive;

        const auto drive = drive_of(joint);
        if (held.joint == NO_JOINT || held.body != body || held.other != other || wanted != held.made_from) {
            m_bodies.remove_joint(held.joint);
            wanted.drive = drive;
            held.joint = m_bodies.create_joint(wanted, other, body);
            held.made_from = wanted;
            held.body = body;
            held.other = other;
        } else if (drive != held.made_from.drive) {
            m_bodies.drive_joint(held.joint, drive);
            held.made_from.drive = drive;
        }
    }

    void JointKeeper::sync(ecs::World& world, const FindBody& find_body) {
        for (auto& held : m_held | std::views::values)
            held.is_present = false;
        std::vector<ecs::Entity> joined;
        world.each<const components::Joint>([&](const ecs::Entity& entity, const auto&) {
            if (entity.has<components::Transform>())
                joined.push_back(entity);
        });
        for (const auto& entity : joined)
            hold(entity, find_body);
        std::erase_if(m_held, [this](const auto& entry) {
            if (!entry.second.is_present)
                m_bodies.remove_joint(entry.second.joint);
            return !entry.second.is_present;
        });
    }

    void JointKeeper::read(ecs::World& world, const f32 dt) {
        for (auto& [id, held] : m_held) {
            if (held.joint == NO_JOINT || !world.is_alive(id))
                continue;
            const auto entity = world.entity(id);
            auto* joint = entity.get_mut<components::Joint>();
            if (!joint)
                continue;
            const auto [value, force] = m_bodies.read_joint(held.joint, dt);
            joint->value = turns(joint->kind) ? degrees(value) : value;
            joint->force = force;
            if (joint->strength <= 0.0f || force <= joint->strength)
                continue;
            joint->is_broken = true;
            m_bodies.remove_joint(std::exchange(held.joint, NO_JOINT));
            held.body = INVALID_BODY;
            m_broken.push_back(entity);
        }
    }

    void JointKeeper::reset() {
        for (const auto& held : m_held | std::views::values)
            m_bodies.remove_joint(held.joint);
        m_held.clear();
        m_broken.clear();
    }

    std::vector<ecs::Entity> JointKeeper::take_broken() {
        return std::exchange(m_broken, {});
    }
} // namespace star::physics
