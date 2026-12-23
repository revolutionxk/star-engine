#include "star/physics/ragdolls.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>

#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/ragdoll.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/rig/rig.hpp"

namespace star::physics {
    constexpr f32 FASTEST_START = 30.0f;
    constexpr f32 HARD_PUSH = 260.0f;

    static Matrix4 matrix_of(const math::Placement<f32>& place) {
        return Matrix4::translate(place.position) * Matrix4::from_quaternion(place.rotation) *
               Matrix4::scale(place.scale);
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

    void Ragdolls::go_along(const ecs::Entity& entity, Doll& doll) const {
        const auto mover = group_above(entity);
        auto* transform = mover.get_mut<components::Transform>();
        if (!transform || !doll.settings.moves_entity || doll.bones.empty())
            return;
        const auto drift = doll.reflexes.take_drift();
        if (drift.length_squared() < 1e-10f)
            return;
        const auto place = ecs::world_position(mover) + drift;
        const auto parent = mover.parent();
        transform->position = parent.is_valid() ? ecs::world_to_local(parent, place) : place;
    }

    void Ragdolls::show_bodies(const Doll& doll, std::vector<Matrix4>& joints, const f32 alpha) const {
        std::vector<Matrix4> moved;
        for (std::size_t i = 0; i < doll.bones.size(); ++i) {
            const auto& [body, joint, before, now] = doll.bones[i];
            moved.push_back(matrix_of({before.position.lerp(now.position, alpha),
                                       before.rotation.slerp(now.rotation, alpha), now.scale}) *
                            joints[doll.plan->parts[i].joint].inversed());
        }
        for (std::size_t joint = 0; joint < joints.size(); ++joint)
            joints[joint] = moved[static_cast<std::size_t>(std::max(doll.plan->part_of[joint], 0))] * joints[joint];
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

        go_along(entity, doll);
        const auto world = ecs::world_matrix(entity);
        for (auto& joint : joints)
            joint = world * joint;
        auto animated = joints;
        doll.settings = *ragdoll;
        doll.floor = ecs::world_position(entity).y;
        doll.wanted.clear();
        for (const auto& part : doll.plan->parts)
            doll.wanted.push_back(joints[part.joint].decompose());

        const bool is_body = ragdoll->state != RagdollState::Animated;
        if (is_body && doll.bones.empty())
            fall(entity, *ragdoll, doll, joints, delta_time);
        else if (!is_body && !doll.bones.empty()) {
            let_go(doll);
            doll.recovering = ragdoll->recovers;
        }
        for (const auto& [impulse, point] : std::exchange(doll.pushes, {})) {
            if (doll.bones.empty())
                break;
            const auto away = [&point](const Bone& bone) { return bone.now.position.distance_squared_to(point); };
            m_bodies.apply_impulse_at(std::ranges::min_element(doll.bones, {}, away)->body, impulse, point);
            doll.reflexes.feel(body_of(doll), point, impulse.length() / HARD_PUSH);
        }

        if (!doll.bones.empty()) {
            show_bodies(doll, joints, alpha);
            const auto& root = joints[doll.plan->parts.front().joint];
            ragdoll->position = {root[3].x, root[3].y, root[3].z};
            doll.shown = joints;
        } else if (doll.recovering > 0.0f && doll.shown.size() == joints.size()) {
            const f32 left = math::smoothstep(0.0f, 1.0f, doll.recovering / std::max(ragdoll->recovers, 1e-3f));
            for (std::size_t i = 0; i < joints.size(); ++i)
                joints[i] = matrix_of(resources::blend(joints[i].decompose(), doll.shown[i].decompose(), left));
            doll.recovering -= delta_time;
        }
        ragdoll->has_fallen = !doll.bones.empty() && (ragdoll->state == RagdollState::Limp ||
                                                      doll.reflexes.mood() != RagdollReflexes::Mood::Standing);
        doll.animated = std::move(animated);
        const auto back = world.inversed();
        for (auto& joint : joints)
            joint = back * joint;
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
