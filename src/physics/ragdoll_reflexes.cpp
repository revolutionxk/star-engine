#include "star/physics/ragdoll_reflexes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "star/physics/components/ragdoll.hpp"
#include "star/physics/ragdolls.hpp"

namespace star::physics {
    constexpr f32 GRAVITY = 9.81f;
    constexpr f32 HIT_SPEED = 2.5f;
    constexpr f32 HARD_HIT = 14.0f;
    constexpr f32 NUMB_SECONDS = 0.7f;
    constexpr f32 KNEE_BEND = 120.0f;
    constexpr f32 HIP_BEND = 85.0f;
    constexpr f32 SPINE_LOAD = 3.0f;
    constexpr f32 WOUND_SECONDS = 1.6f;
    constexpr f32 STEP_SECONDS = 0.26f;
    constexpr f32 STEP_EFFORT = 4.0f;
    constexpr f32 STEP_LIFT = 0.2f;
    constexpr f32 STEP_AT = 0.2f;
    constexpr f32 FALL_AT = 1.7f;
    constexpr f32 RISE_SECONDS = 1.6f;
    constexpr f32 TROUBLED_SECONDS = 0.8f;
    constexpr f32 LEAST_UPRIGHT = 0.5f;
    constexpr f32 FOOT_SETTLES = 4.0f;
    constexpr f32 LEFT_BEHIND = 0.25f;
    constexpr f32 WALKING_SPEED = 0.3f;
    constexpr f32 STILL_SECONDS = 0.15f;
    constexpr f32 LONGEST_FALL = 6.0f;

    static Vector3 flat(const Vector3& v) {
        return {v.x, 0.0f, v.z};
    }

    static Vector3 straight(const Vector3& v, const Vector3& otherwise) {
        const f32 size = v.length();
        return size > 1e-5f ? v / size : otherwise;
    }

    static Quaternion turn_between(const Vector3& from, const Vector3& to) {
        const f32 along = from.dot(to);
        if (along < -0.9999f) {
            const auto aside = from.cross(std::abs(from.x) < 0.9f ? Vector3::right() : Vector3::up()).normalized();
            return {aside.x, aside.y, aside.z, 0.0f};
        }
        const auto axis = from.cross(to);
        return Quaternion{axis.x, axis.y, axis.z, 1.0f + along}.normalized();
    }

    static Vector3 axis_of(const RagdollBody& body, const u32 part) {
        return body.wanted[part].rotation * body.plan.parts[part].axis;
    }

    static Vector3 tip_of(const RagdollBody& body, const u32 part) {
        const auto& bone = body.bones[part].now;
        const auto& described = body.plan.parts[part];
        return bone.position + bone.rotation * described.axis * (described.length * std::abs(bone.scale.x));
    }

    static Vector3 end_of(const RagdollBody& body, const std::vector<u32>& parts) {
        return parts.size() > 2 ? body.bones[parts[2]].now.position : tip_of(body, parts.back());
    }

    void RagdollReflexes::wake(const RagdollBody& body) {
        const auto count = body.plan.parts.size();
        const f32 size = std::abs(body.bones[0].now.scale.x) / body.plan.size;
        *this = {};
        m_hip_height = std::max(body.plan.hips * size, 1e-2f);
        m_ankle = body.plan.ankle * size;
        m_aim.assign(count, Quaternion::identity());
        m_numb.assign(count, 0.0f);
        m_load.assign(count, SPINE_LOAD);
        m_speeds.assign(count, {});
        const auto measure = [&](const std::vector<std::vector<u32>>& chains, std::vector<Limb>& limbs,
                                 const f32 load) {
            for (const auto& chain : chains) {
                const auto& middle = body.bones[chain[1]].now.position;
                limbs.push_back({.parts = chain,
                                 .upper = body.bones[chain[0]].now.position.distance_to(middle),
                                 .lower = middle.distance_to(end_of(body, chain))});
                for (const u32 part : chain)
                    m_load[part] = load;
            }
        };
        measure(body.plan.legs, m_legs, 1.3f);
        measure(body.plan.arms, m_arms, 0.7f);
        m_last_wanted = body.wanted[0].position;
    }

    f32 RagdollReflexes::bend_of(const u32 part) const {
        const auto is_at = [part](const std::size_t place) {
            return [part, place](const Limb& limb) { return limb.parts[place] == part; };
        };
        if (std::ranges::any_of(m_legs, is_at(1)) || std::ranges::any_of(m_arms, is_at(1)))
            return KNEE_BEND;
        return std::ranges::any_of(m_legs, is_at(0)) || std::ranges::any_of(m_arms, is_at(0)) ? HIP_BEND : 0.0f;
    }

    void RagdollReflexes::change_mood(const Mood mood) {
        m_mood = mood;
        m_since = m_calm = m_airborne = 0.0f;
        m_has_feet = false;
    }

    RagdollReflexes::Senses RagdollReflexes::sense(const PhysicsWorld& world, const RagdollBody& body) const {
        Senses senses{.hips = body.bones[0].now.position,
                      .hips_velocity = world.linear_velocity(body.bones[0].body),
                      .up = body.bones[0].now.rotation * body.wanted[0].rotation.inverse() * Vector3::up()};
        f32 whole = 0.0f;
        for (std::size_t i = 0; i < body.bones.size(); ++i) {
            const f32 share = body.plan.parts[i].share;
            senses.center += (body.bones[i].now.position + tip_of(body, static_cast<u32>(i))) * (0.5f * share);
            senses.velocity += world.linear_velocity(body.bones[i].body) * share;
            whole += share;
        }
        senses.center = senses.center / whole;
        senses.velocity = senses.velocity / whole;
        const Ray down{senses.hips, Vector3::down()};
        if (const auto hit = world.raycast(down, m_hip_height * 3.0f, {.ignored_group = body.group})) {
            senses.ground = hit->point.y;
            senses.has_ground = hit->distance < m_hip_height * 1.3f;
        } else
            senses.ground = body.floor;
        return senses;
    }

    void RagdollReflexes::feel(const RagdollBody& body, const Vector3& point, const f32 strength) {
        if (m_numb.size() != body.bones.size())
            return;
        u32 hit = 0;
        f32 closest = std::numeric_limits<f32>::max();
        for (u32 i = 0; i < body.bones.size(); ++i) {
            const auto middle = (body.bones[i].now.position + tip_of(body, i)) * 0.5f;
            if (const f32 away = middle.distance_squared_to(point); away < closest) {
                closest = away;
                hit = i;
            }
        }
        const f32 numb = std::clamp(strength, 0.0f, m_load[hit] > SPINE_LOAD * 0.9f ? 0.45f : 1.0f);
        m_numb[hit] = std::max(m_numb[hit], numb);
        for (u32 i = 0; i < body.bones.size(); ++i)
            if (body.plan.parts[i].parent == static_cast<i32>(hit) ||
                body.plan.parts[hit].parent == static_cast<i32>(i))
                m_numb[i] = std::max(m_numb[i], numb * 0.5f);
        m_troubled = TROUBLED_SECONDS;
        const auto& bone = body.bones[hit].now;
        if (strength > 0.12f)
            m_wounds = {{hit, bone.rotation.inverse() * (point - bone.position), 0.0f}};
    }

    void RagdollReflexes::notice_hits(const PhysicsWorld& world, const RagdollBody& body, const f32 dt) {
        for (u32 i = 0; i < body.bones.size(); ++i) {
            const auto speed = world.linear_velocity(body.bones[i].body);
            const f32 change = (speed - m_speeds[i]).length();
            m_speeds[i] = speed;
            m_numb[i] = std::max(m_numb[i] - dt / NUMB_SECONDS, 0.0f);
            if (change > HIT_SPEED && m_mood == Mood::Standing)
                feel(body, (body.bones[i].now.position + tip_of(body, i)) * 0.5f, change / HARD_HIT);
        }
    }

    void RagdollReflexes::reach(const RagdollBody& body, const Limb& limb, const Vector3& target, const Vector3& bend) {
        const u32 first = limb.parts[0];
        const u32 second = limb.parts[1];
        const auto start = body.bones[first].now.position;
        const f32 upper = std::max(limb.upper, 1e-3f);
        const f32 lower = std::max(limb.lower, 1e-3f);
        const auto way = straight(target - start, Vector3::down());
        const f32 away =
            std::clamp((target - start).length(), std::abs(upper - lower) + 1e-3f, (upper + lower) * 0.995f);
        const f32 cosine =
            std::clamp((upper * upper + away * away - lower * lower) / (2.0f * upper * away), -1.0f, 1.0f);
        const auto outwards = straight(bend - way * bend.dot(way), Vector3::forward());
        const auto along_upper = way * cosine + outwards * std::sqrt(1.0f - cosine * cosine);
        const auto along_lower = straight(start + way * away - (start + along_upper * upper), way);

        const auto bent = turn_between(axis_of(body, first), along_upper);
        const auto upper_turn = bent * body.wanted[first].rotation;
        const auto lower_before = bent * body.wanted[second].rotation;
        const auto lower_turn = turn_between(lower_before * body.plan.parts[second].axis, along_lower) * lower_before;
        const auto above = static_cast<std::size_t>(std::max(body.plan.parts[first].parent, 0));
        m_aim[first] = body.bones[above].now.rotation.inverse() * upper_turn;
        m_aim[second] = upper_turn.inverse() * lower_turn;
        if (limb.parts.size() > 2)
            m_aim[limb.parts[2]] = lower_turn.inverse() * body.wanted[limb.parts[2]].rotation;
    }

    bool RagdollReflexes::are_feet_moving(const RagdollBody& body, const f32 dt) {
        f32 furthest = 0.0f;
        for (std::size_t i = 0; i < std::min(m_legs.size(), m_wanted_feet.size()); ++i) {
            const auto place = body.wanted[m_legs[i].parts[1]].position - body.wanted[0].position;
            furthest = std::max(furthest, (place - m_wanted_feet[i]).length());
            m_wanted_feet[i] = place;
        }
        m_since_moved = furthest > WALKING_SPEED * dt ? 0.0f : m_since_moved + dt;
        return m_since_moved < STILL_SECONDS;
    }

    void RagdollReflexes::keep_feet(const PhysicsWorld& world, const RagdollBody& body, const Senses& senses,
                                    const f32 dt) {
        const auto capture = flat(senses.center) + flat(senses.velocity) * std::sqrt(m_hip_height / GRAVITY);
        const bool is_stepping = m_feet[0].time < 1.0f || m_feet[1].time < 1.0f;
        for (std::size_t i = 0; i < 2; ++i) {
            const auto now = end_of(body, m_legs[i].parts);
            const bool has_slid = m_feet[i].time >= 1.0f && flat(now - m_feet[i].place).length() > m_hip_height * 0.3f;
            const Vector3 on_ground{now.x, senses.ground + m_ankle, now.z};
            if (!m_has_feet || has_slid)
                m_feet[i] = {.place = on_ground};
            else if (m_feet[i].time >= 1.0f)
                m_feet[i].place = m_feet[i].place.lerp(on_ground, std::min(dt * FOOT_SETTLES, 1.0f));
        }
        m_has_feet = true;
        const auto support = flat(m_feet[0].place + m_feet[1].place) * 0.5f;
        if (m_troubled <= 0.0f)
            m_usual_lean += (capture - support - m_usual_lean) * std::min(dt * 3.0f, 1.0f);
        if (const f32 most = m_hip_height * 0.12f; m_usual_lean.length() > most)
            m_usual_lean = m_usual_lean * (most / m_usual_lean.length());
        const auto lean = capture - support - m_usual_lean;
        const f32 leaning = lean.length();
        if (leaning > m_hip_height * STEP_AT || is_stepping)
            m_troubled = TROUBLED_SECONDS;
        if (leaning > m_hip_height * FALL_AT) {
            change_mood(Mood::Falling);
            return;
        }

        const auto forward = straight(flat(body.wanted[0].rotation * body.plan.forward), Vector3::forward());
        if (!is_stepping && leaning > m_hip_height * STEP_AT) {
            const auto way = lean / leaning;
            const auto aside = forward.cross(Vector3::up());
            const bool is_sideways = std::abs(way.dot(aside)) > std::abs(way.dot(forward));
            const auto along = [&](const std::size_t i) { return (m_feet[i].place - support).dot(way); };
            std::size_t moving = along(0) < along(1) ? 0 : 1;
            if (is_sideways)
                moving = 1 - moving;
            else if (std::abs(along(0) - along(1)) < m_hip_height * 0.08f)
                moving = 1 - m_last_step;
            const auto& hip = body.bones[m_legs[moving].parts[0]].now.position;
            const auto spread = flat(hip - senses.hips);
            auto place = capture - m_usual_lean + way * (m_hip_height * 0.1f) + spread;
            const auto from_hip = place - flat(hip);
            const f32 longest = (m_legs[moving].upper + m_legs[moving].lower) * 0.85f;
            if (from_hip.length() > longest)
                place = flat(hip) + from_hip * (longest / from_hip.length());
            const Ray down{{place.x, senses.hips.y, place.z}, Vector3::down()};
            const auto ground = world.raycast(down, m_hip_height * 2.0f, {.ignored_group = body.group});
            place.y = (ground ? ground->point.y : senses.ground) + m_ankle;
            m_feet[moving] = {.place = m_feet[moving].place, .from = m_feet[moving].place, .to = place, .time = 0.0f};
            m_last_step = static_cast<u32>(moving);
        }

        for (std::size_t i = 0; i < 2; ++i) {
            auto& foot = m_feet[i];
            if (foot.time < 1.0f) {
                foot.time = std::min(foot.time + dt / STEP_SECONDS, 1.0f);
                foot.place = foot.from.lerp(foot.to, math::smoothstep(0.0f, 1.0f, foot.time)) +
                             Vector3::up() * (std::sin(foot.time * std::numbers::pi_v<f32>) * m_hip_height * STEP_LIFT);
            }
            reach(body, m_legs[i], foot.place, forward);
            for (const u32 part : m_legs[i].parts)
                m_effort[part] = foot.time < 1.0f ? STEP_EFFORT : 1.5f;
        }
        if (is_stepping || m_troubled <= 0.0f)
            return;
        const auto stood = flat(body.wanted[0].position + m_drift);
        const auto planted = flat(m_feet[0].place + m_feet[1].place) * 0.5f + m_usual_lean;
        m_drift += (planted - stood) * std::min(dt * 5.0f, 1.0f);
    }

    static Spring spring_of(const f32 weight, const f32 frequency, const f32 damping, const f32 most) {
        const f32 speed = 2.0f * std::numbers::pi_v<f32> * frequency;
        return {weight * speed * speed, 2.0f * damping * weight * speed, most};
    }

    void RagdollReflexes::hold_up(PhysicsWorld& world, const RagdollBody& body, const Senses& senses, const f32 share) {
        const f32 mass = body.settings.mass;
        const f32 weight = mass * GRAVITY;
        const f32 spin = mass * m_hip_height * m_hip_height * 0.4f;
        const f32 torque = weight * m_hip_height * (0.25f + 0.9f * body.settings.balance) * share;
        if (m_hips_hold == NO_JOINT)
            m_hips_hold = world.hold_body(body.bones[0].body);
        const auto along =
            spring_of(mass, 0.9f, 0.9f, (weight * 0.8f * body.settings.balance + mass * m_drive) * share);
        const auto stood = body.wanted[0].position + m_drift + m_pace * (along.damping / along.stiffness);
        const f32 height = std::lerp(m_rise_from, body.wanted[0].position.y - body.floor, m_risen);
        world.drive_hold(m_hips_hold,
                         {.position = {stood.x, senses.ground + height, stood.z},
                          .rotation = body.wanted[0].rotation,
                          .along = along,
                          .up = senses.has_ground ? spring_of(mass, 3.0f, 1.0f, weight * 1.8f * share) : Spring{},
                          .turn = spring_of(spin, 2.5f, 1.0f, torque)});
        const i32 chest = m_arms.empty() ? -1 : body.plan.parts[m_arms[0].parts[0]].parent;
        if (chest <= 0)
            return;
        const auto part = static_cast<std::size_t>(chest);
        if (m_chest_hold == NO_JOINT)
            m_chest_hold = world.hold_body(body.bones[part].body);
        const f32 firm = std::max(1.0f - 1.8f * std::ranges::max(m_numb), 0.05f);
        world.drive_hold(m_chest_hold, {.rotation = body.wanted[part].rotation,
                                        .turn = spring_of(spin * 0.6f * firm, 2.5f, 1.0f, torque * 0.7f * firm)});
    }

    void RagdollReflexes::let_down(PhysicsWorld& world) const {
        world.drive_hold(m_hips_hold, {});
        world.drive_hold(m_chest_hold, {});
    }

    void RagdollReflexes::stand(PhysicsWorld& world, const RagdollBody& body, const Senses& senses, const f32 dt) {
        const auto moved = flat(body.wanted[0].position - m_last_wanted) + flat(m_taken);
        const auto faster = (moved / dt - m_pace) * std::min(dt * 12.0f, 1.0f);
        const bool is_walking = moved.length() > WALKING_SPEED * dt || are_feet_moving(body, dt);
        m_pace += faster;
        m_drive = faster.length() / dt + (is_walking ? GRAVITY * 0.6f : 0.0f);
        m_drift.y = senses.ground - body.floor;
        if (body.settings.takes_steps && m_legs.size() == 2 && !is_walking)
            keep_feet(world, body, senses, dt);
        else
            m_has_feet = false;
        if (m_mood != Mood::Standing)
            return;
        m_airborne = senses.has_ground ? 0.0f : m_airborne + dt;
        const f32 away = flat(senses.hips - body.wanted[0].position - m_drift).length() - m_pace.length() * 0.3f;
        const f32 standing = body.wanted[0].position.y - body.floor;
        const f32 thrown = flat(senses.velocity - m_pace).length() * std::sqrt(m_hip_height / GRAVITY);
        const bool is_swept =
            is_walking && std::ranges::max(m_numb) > 0.2f && thrown > m_hip_height * (0.8f + body.settings.balance);
        if (away > m_hip_height * LEFT_BEHIND)
            m_troubled = TROUBLED_SECONDS;
        if (is_swept || senses.up.y < LEAST_UPRIGHT || away > m_hip_height * 0.75f || m_airborne > 0.35f ||
            (senses.has_ground && senses.hips.y - senses.ground < standing * 0.55f)) {
            change_mood(Mood::Falling);
            return;
        }
        hold_up(world, body, senses, 1.0f);
    }

    void RagdollReflexes::fall(const RagdollBody& body, const Senses& senses) {
        if (!body.settings.protects || senses.hips.y - senses.ground < m_hip_height * 0.35f)
            return;
        const auto lean = flat(senses.velocity).length() > 0.4f ? flat(senses.velocity) : flat(senses.up);
        const auto way = straight(lean, Vector3::forward());
        for (const auto& arm : m_arms) {
            const auto shoulder = body.bones[arm.parts[0]].now.position;
            const f32 length = arm.upper + arm.lower;
            auto target = shoulder + way * (length * 0.55f) + Vector3::down() * (length * 0.65f) +
                          straight(flat(shoulder - senses.hips), {}) * (length * 0.15f);
            target.y = std::max(target.y, senses.ground + length * 0.08f);
            reach(body, arm, target, Vector3::up() - way);
        }
    }

    void RagdollReflexes::hold_wounds(const RagdollBody& body, const f32 dt) {
        for (auto& wound : m_wounds)
            wound.time += dt;
        std::erase_if(m_wounds, [](const Wound& wound) { return wound.time > WOUND_SECONDS; });
        if (m_wounds.empty() || !body.settings.protects || m_wounds.back().time < 0.12f)
            return;
        const auto& wound = m_wounds.back();
        const auto& bone = body.bones[wound.part].now;
        const auto place = bone.position + bone.rotation * wound.place;
        const Limb* closest = nullptr;
        f32 nearest = std::numeric_limits<f32>::max();
        for (const auto& arm : m_arms) {
            const f32 away = body.bones[arm.parts[0]].now.position.distance_to(place);
            if (!std::ranges::contains(arm.parts, wound.part) &&
                away < std::min(nearest, (arm.upper + arm.lower) * 1.1f)) {
                nearest = away;
                closest = &arm;
            }
        }
        if (closest)
            reach(body, *closest, place, Vector3::down());
    }

    void RagdollReflexes::flex(PhysicsWorld& world, const RagdollBody& body, const f32 strength) const {
        for (u32 i = 0; i < body.bones.size(); ++i) {
            if (body.bones[i].joint == NO_JOINT)
                continue;
            const f32 tension = std::max(body.settings.muscles * strength * (1.0f - 0.92f * m_numb[i]), 0.0f);
            const f32 load = m_load[i] * m_effort[i];
            const f32 stiffness = std::max(body.settings.mass * m_hip_height * 16.0f * tension * load, 1.0f);
            world.drive_joint(body.bones[i].joint,
                              {.motor = JointMotor::Target,
                               .strength = body.settings.mass * 10.0f * tension * load,
                               .friction = body.settings.mass * 0.01f,
                               .turn = m_aim[i],
                               .stiffness = stiffness,
                               .damping = std::sqrt(stiffness * body.settings.mass * 0.004f) * 2.0f});
        }
    }

    void RagdollReflexes::follow_hips(const RagdollBody& body, const Senses& senses) {
        m_drift += flat(senses.hips - body.wanted[0].position - m_drift);
        m_drift.y = senses.ground - body.floor;
    }

    void RagdollReflexes::go_limp(PhysicsWorld& world, const RagdollBody& body) {
        if (!std::exchange(m_is_limp, true)) {
            for (const auto& bone : body.bones)
                world.drive_joint(bone.joint, {.friction = body.settings.mass * 0.004f});
            let_down(world);
            change_mood(Mood::Falling);
        }
        follow_hips(body, sense(world, body));
    }

    void RagdollReflexes::act(PhysicsWorld& world, const RagdollBody& body, const f32 dt) {
        if (m_aim.size() != body.bones.size())
            return;
        if (body.settings.state == RagdollState::Limp) {
            go_limp(world, body);
            return;
        }
        m_is_limp = false;
        m_troubled = std::max(m_troubled - dt, 0.0f);
        notice_hits(world, body, dt);
        const auto senses = sense(world, body);
        for (u32 i = 0; i < body.bones.size(); ++i) {
            const i32 parent = body.plan.parts[i].parent;
            m_aim[i] = parent < 0
                           ? body.wanted[i].rotation
                           : body.wanted[static_cast<std::size_t>(parent)].rotation.inverse() * body.wanted[i].rotation;
        }
        m_since += dt;
        m_effort.assign(body.bones.size(), 1.0f);

        f32 strength = 1.0f;
        switch (m_mood) {
            case Mood::Standing:
                m_risen = 1.0f;
                stand(world, body, senses, dt);
                break;
            case Mood::Falling:
                strength = 0.4f;
                let_down(world);
                fall(body, senses);
                m_calm = senses.velocity.length() < 0.35f ? m_calm + dt : 0.0f;
                if (m_calm > 0.5f || m_since > LONGEST_FALL)
                    change_mood(Mood::Lying);
                break;
            case Mood::Lying:
                strength = 0.12f;
                if (body.settings.gets_up > 0.0f && m_since > body.settings.gets_up) {
                    m_rise_from = std::max(senses.hips.y - senses.ground, 0.0f);
                    change_mood(Mood::Rising);
                }
                break;
            case Mood::Rising:
                m_risen = math::smoothstep(0.0f, 1.0f, m_since / RISE_SECONDS);
                strength = 0.35f + 0.65f * m_risen;
                hold_up(world, body, senses, 0.45f + 0.55f * m_risen);
                if (m_since > RISE_SECONDS)
                    change_mood(senses.up.y > LEAST_UPRIGHT ? Mood::Standing : Mood::Falling);
                break;
        }
        if (m_mood == Mood::Falling || m_mood == Mood::Lying)
            follow_hips(body, senses);
        if (m_mood == Mood::Standing)
            hold_wounds(body, dt);
        flex(world, body, strength);
        m_last_wanted = body.wanted[0].position;
        m_taken = {};
    }
} // namespace star::physics
