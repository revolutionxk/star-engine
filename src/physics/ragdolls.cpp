#include "star/physics/ragdolls.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>

#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/ragdoll.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/rig/rig.hpp"

namespace star::physics {
    constexpr f32 FASTEST_START = 30.0f;
    constexpr f32 HARD_PUSH = 260.0f;
    constexpr f32 LONGEST_JUMP = 1.0f;
    constexpr f32 REACTION_SECONDS = 0.06f;

    static Matrix4 matrix_of(const math::Placement<f32>& place) {
        return Matrix4::translate(place.position) * Matrix4::from_quaternion(place.rotation) *
               Matrix4::scale(place.scale);
    }

    static std::vector<Matrix4> mix(const resources::Rig& rig, const std::vector<Matrix4>& from,
                                    const std::vector<Matrix4>& to, const f32 amount) {
        if (amount <= 0.0f || amount >= 1.0f)
            return amount <= 0.0f ? from : to;
        std::vector<Matrix4> mixed;
        mixed.reserve(from.size());
        for (std::size_t i = 0; i < from.size(); ++i) {
            if (rig.joints[i].parent < 0) {
                mixed.push_back(matrix_of(resources::blend(from[i].decompose(), to[i].decompose(), amount)));
                continue;
            }
            const auto parent = static_cast<std::size_t>(rig.joints[i].parent);
            const auto start = (from[parent].inversed() * from[i]).decompose();
            const auto end = (to[parent].inversed() * to[i]).decompose();
            mixed.push_back(mixed[parent] * matrix_of(resources::blend(start, end, amount)));
        }
        return mixed;
    }

    static Vector3 held_back(const Vector3& velocity) {
        const f32 speed = velocity.length();
        return speed > FASTEST_START ? velocity * (FASTEST_START / speed) : velocity;
    }

    static Vector3 spin_between(const Quaternion& from, const Quaternion& to, const f32 seconds) {
        auto turn = to * from.inverse();
        if (turn.w < 0.0f)
            turn = {-turn.x, -turn.y, -turn.z, -turn.w};
        const Vector3 axis{turn.x, turn.y, turn.z};
        const f32 size = axis.length();
        return size > 1e-5f ? axis * (2.0f * std::atan2(size, turn.w) / (size * seconds)) : Vector3{0.0f, 0.0f, 0.0f};
    }

    void Ragdolls::take_meshes_from(const resources::ResourceManager& resources, MeshFinder find_meshes) {
        m_resources = &resources;
        m_find_meshes = std::move(find_meshes);
    }

    void Ragdolls::remember() {
        for (auto& doll : m_dolls | std::views::values)
            for (auto& bone : doll.bones) {
                bone.before = bone.now;
                (void)m_bodies.body_transform(bone.body, bone.now.position, bone.now.rotation);
            }
    }

    void Ragdolls::fall(const ecs::Entity& entity, const components::Ragdoll& ragdoll, Doll& doll,
                        const std::vector<Matrix4>& joints, const f32 delta_time) {
        doll.group = group_above(entity).id();
        for (const auto& part : doll.plan->parts) {
            Bone bone;
            bone.now = bone.before = joints[part.joint].decompose();
            doll.bones.push_back(bone);
        }
        doll.reflexes.wake(body_of(doll));
        for (u32 i = 0; i < doll.bones.size(); ++i) {
            const auto& part = doll.plan->parts[i];
            auto& bone = doll.bones[i];
            auto capsule = capsule_around(part, bone.now.scale, ragdoll.thickness);
            capsule.friction = ragdoll.friction;
            bone.body = m_bodies.create_body({.colliders = {capsule},
                                              .position = bone.now.position,
                                              .rotation = bone.now.rotation,
                                              .layer = ragdoll.layer,
                                              .owner = entity.id(),
                                              .group = doll.group,
                                              .mass = std::max(ragdoll.mass * part.share, 0.01f)});
            if (doll.animated.size() == joints.size() && delta_time > 0.0f) {
                const auto earlier = doll.animated[part.joint].decompose();
                m_bodies.set_linear_velocity(bone.body, held_back((bone.now.position - earlier.position) / delta_time));
                m_bodies.set_angular_velocity(bone.body,
                                              held_back(spin_between(earlier.rotation, bone.now.rotation, delta_time)));
            }
            if (part.parent >= 0) {
                const auto& parent = doll.bones[static_cast<std::size_t>(part.parent)];
                bone.joint = m_bodies.create_joint(
                    {.kind = JointKind::Ball,
                     .on_other = {parent.now.rotation.inverse() * (bone.now.position - parent.now.position),
                                  part.axis_in_parent, part.side_in_parent},
                     .on_body = {{0.0f, 0.0f, 0.0f}, part.axis, part.side},
                     .has_limits = true,
                     .lowest = -radians(ragdoll.twist),
                     .highest = radians(ragdoll.twist),
                     .swing = radians(std::max(ragdoll.swing, doll.reflexes.bend_of(i)))},
                    parent.body, bone.body);
            }
        }
    }

    RagdollBody Ragdolls::body_of(const Doll& doll) {
        return {.plan = *doll.plan,
                .bones = doll.bones,
                .wanted = doll.wanted,
                .settings = doll.settings,
                .group = doll.group,
                .floor = doll.floor};
    }

    void Ragdolls::act(const f32 dt) {
        for (auto& doll : m_dolls | std::views::values)
            if (!doll.bones.empty())
                doll.reflexes.act(m_bodies, body_of(doll), dt);
    }

    void Ragdolls::notice_jumps(const ecs::Entity& entity, Doll& doll, const f32 delta_time) {
        const auto place = ecs::world_position(group_above(entity));
        const f32 furthest = LONGEST_JUMP + FASTEST_START * delta_time;
        if (!doll.bones.empty() && place.distance_squared_to(doll.place) > furthest * furthest) {
            let_go(doll);
            doll.animated.clear();
        }
    }

    void Ragdolls::go_along(const ecs::Entity& entity, Doll& doll) const {
        const auto mover = group_above(entity);
        doll.place = ecs::world_position(mover);
        auto* transform = mover.get_mut<components::Transform>();
        const bool is_calm = doll.settings.state == RagdollState::Reacts && doll.share <= 0.0f;
        if (!transform || !doll.settings.moves_entity || doll.bones.empty() || is_calm)
            return;
        auto drift = doll.reflexes.take_drift();
        if (mover.has<components::CharacterController>())
            drift.y = 0.0f;
        if (drift.length_squared() < 1e-10f)
            return;
        doll.place += drift;
        const auto parent = mover.parent();
        transform->position = parent.is_valid() ? ecs::world_to_local(parent, doll.place) : doll.place;
    }

    void Ragdolls::take_pushes(Doll& doll) {
        for (const auto& [impulse, point] : std::exchange(doll.pushes, {})) {
            if (doll.bones.empty())
                return;
            const auto away = [&point](const Bone& bone) { return bone.now.position.distance_squared_to(point); };
            m_bodies.apply_impulse_at(std::ranges::min_element(doll.bones, {}, away)->body, impulse, point);
            doll.reflexes.feel(body_of(doll), point, impulse.length() / HARD_PUSH);
        }
    }

    std::vector<Matrix4> Ragdolls::pose_of_bodies(const Doll& doll, const std::vector<Matrix4>& joints,
                                                  const f32 alpha) {
        std::vector<Matrix4> moved;
        for (std::size_t i = 0; i < doll.bones.size(); ++i) {
            const auto& [body, joint, before, now] = doll.bones[i];
            moved.push_back(matrix_of({before.position.lerp(now.position, alpha),
                                       before.rotation.slerp(now.rotation, alpha), now.scale}) *
                            joints[doll.plan->parts[i].joint].inversed());
        }
        auto pose = joints;
        for (std::size_t joint = 0; joint < pose.size(); ++joint)
            pose[joint] = moved[static_cast<std::size_t>(std::max(doll.plan->part_of[joint], 0))] * pose[joint];
        return pose;
    }

    void Ragdolls::let_go(Doll& doll) {
        for (const auto& bone : doll.bones)
            m_bodies.remove_body(bone.body);
        doll.bones.clear();
    }

    void Ragdolls::pose(const ecs::Entity& entity, const resources::Rig& rig, std::vector<Matrix4>& joints,
                        const f32 delta_time, const f32 alpha) {
        auto* ragdoll = entity.get_mut<components::Ragdoll>();
        if (!ragdoll || !m_resources)
            return;
        auto& doll = m_dolls[entity.id()];
        if (doll.rig != &rig || !doll.plan) {
            let_go(doll);
            std::vector<PlacedMesh> meshes;
            if (m_find_meshes)
                m_find_meshes(entity, meshes);
            doll.rig = &rig;
            doll.plan = std::make_shared<RagdollPlan>(plan_ragdoll(rig, meshes, *m_resources));
        }
        if (doll.plan->parts.empty())
            return;

        doll.settings = *ragdoll;
        notice_jumps(entity, doll, delta_time);
        go_along(entity, doll);
        const auto world = ecs::world_matrix(entity);
        const auto back = world.inversed();
        auto animated = joints;
        for (auto& joint : animated)
            joint = world * joint;
        doll.floor = ecs::world_position(entity).y;
        doll.wanted.clear();
        for (const auto& part : doll.plan->parts)
            doll.wanted.push_back(animated[part.joint].decompose());

        const bool is_body = ragdoll->state != RagdollState::Animated;
        if (is_body && doll.bones.empty()) {
            fall(entity, *ragdoll, doll, animated, delta_time);
            doll.share = 0.0f;
        } else if (!is_body && !doll.bones.empty()) {
            let_go(doll);
            doll.recovering = ragdoll->recovers;
            for (auto& joint : doll.shown)
                joint = back * joint;
        }
        take_pushes(doll);

        if (!doll.bones.empty()) {
            const f32 recovery = std::max(ragdoll->recovers, 1e-3f);
            const bool was_shown = doll.share > 0.0f;
            if (ragdoll->state != RagdollState::Reacts)
                doll.share = 1.0f;
            else
                doll.share += doll.reflexes.is_troubled() ? delta_time / REACTION_SECONDS : -delta_time / recovery;
            doll.share = std::clamp(doll.share, 0.0f, 1.0f);
            const auto bodies = pose_of_bodies(doll, animated, alpha);
            doll.shown = mix(rig, animated, bodies, math::smoothstep(0.0f, 1.0f, doll.share) * ragdoll->weight);
            const auto& hips = bodies[doll.plan->parts.front().joint];
            ragdoll->position = {hips[3].x, hips[3].y, hips[3].z};
            for (std::size_t i = 0; i < joints.size(); ++i)
                joints[i] = back * doll.shown[i];
            if (was_shown && doll.share <= 0.0f)
                let_go(doll);
        } else if (doll.recovering > 0.0f && doll.shown.size() == joints.size()) {
            joints = mix(rig, joints, doll.shown,
                         math::smoothstep(0.0f, 1.0f, doll.recovering / std::max(ragdoll->recovers, 1e-3f)));
            doll.recovering -= delta_time;
        }
        ragdoll->has_fallen = !doll.bones.empty() && (ragdoll->state == RagdollState::Limp ||
                                                      doll.reflexes.mood() != RagdollReflexes::Mood::Standing);
        doll.animated = std::move(animated);
    }

    void Ragdolls::push(const ecs::Entity& entity, const Vector3& impulse, const Vector3& point) {
        const auto* ragdoll = entity.is_valid() ? entity.get<components::Ragdoll>() : nullptr;
        if (ragdoll && ragdoll->state != RagdollState::Animated)
            m_dolls[entity.id()].pushes.push_back({impulse, point});
    }

    void Ragdolls::forget_missing(const ecs::World& world) {
        std::erase_if(m_dolls, [&](auto& entry) {
            if (world.is_alive(entry.first) && world.entity(entry.first).template has<components::Ragdoll>())
                return false;
            let_go(entry.second);
            return true;
        });
    }

    void Ragdolls::reset() {
        for (auto& doll : m_dolls | std::views::values)
            let_go(doll);
        m_dolls.clear();
    }
} // namespace star::physics
