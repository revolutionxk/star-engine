#include "star/animation/animation.hpp"

#include <algorithm>
#include <cmath>

#include "star/animation/components/animator.hpp"
#include "star/animation/components/attachment.hpp"
#include "star/animation/pose.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::animation {
    static f32 inside(const f32 time, const f32 seconds, const bool loops) {
        if (seconds <= 0.0f)
            return 0.0f;
        if (!loops)
            return std::clamp(time, 0.0f, seconds);
        const f32 rest = std::fmod(time, seconds);
        return rest < 0.0f ? rest + seconds : rest;
    }

    static f32 length_of(const resources::Rig& rig, const std::string& clip) {
        const auto* found = rig.clip(clip);
        return found ? found->seconds : 0.0f;
    }

    static void change_clip(components::Animator& animator, Pose& pose, const f32 delta_time) {
        auto& current = pose.current;
        if (animator.clip == current.name)
            return;
        const bool can_fade = delta_time > 0.0f && animator.fade > 0.0f && !current.name.empty();
        if (can_fade)
            pose.fading.push_back(current);
        else
            pose.fading.clear();
        if (!current.name.empty() && animator.time == current.time)
            animator.time = 0.0f;
        current = {.name = animator.clip, .weight = can_fade ? 0.0f : 1.0f};
    }

    static void advance(const resources::Rig& rig, components::Animator& animator, Pose& pose, const f32 delta_time) {
        const f32 step = animator.is_playing ? delta_time * animator.speed : 0.0f;
        for (auto& clip : pose.fading)
            clip.time = inside(clip.time + step, length_of(rig, clip.name), clip.loops);

        auto& current = pose.current;
        animator.time = inside(animator.time + step, length_of(rig, animator.clip), animator.loops);
        current.time = animator.time;
        current.loops = animator.loops;
        current.weight = animator.fade > 0.0f ? std::min(current.weight + delta_time / animator.fade, 1.0f) : 1.0f;
        if (current.weight >= 1.0f)
            pose.fading.clear();
    }

    static std::vector<Matrix4> joints_of(const resources::Rig& rig, const Pose& pose) {
        auto result = rig.rest_pose();
        const auto add = [&](const FadingClip& clip, const f32 weight) {
            auto layer = rig.rest_pose();
            if (const auto* found = rig.clip(clip.name))
                found->sample(clip.time, layer);
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = resources::blend(result[i], layer[i], weight);
        };
        for (std::size_t i = 0; i < pose.fading.size(); ++i)
            add(pose.fading[i], i == 0 ? 1.0f : pose.fading[i].weight);
        add(pose.current, pose.fading.empty() ? 1.0f : pose.current.weight);
        return rig.place(result);
    }

    static void give_poses(ecs::World& world) {
        std::vector<ecs::Entity> without;
        world.each<const components::Animator>([&](const ecs::Entity& entity, const auto&) {
            if (!entity.has<Pose>())
                without.push_back(entity);
        });
        for (auto& entity : without)
            entity.add<Pose>();
    }

    static void follow_joints(const ecs::World& world, const resources::ResourceManager& resources) {
        world.each<const components::Attachment, components::Transform>(
            [&](const ecs::Entity& entity, const auto& attachment, auto& transform) {
                const auto [animated, pose] = pose_above(entity.parent());
                const auto* rig = pose ? resources.get(pose->rig) : nullptr;
                const auto joint = rig ? rig->joint(attachment.joint) : std::nullopt;
                if (!joint || *joint >= pose->joints.size())
                    return;
                Matrix4 between = Matrix4::identity();
                for (auto above = entity.parent(); above != animated; above = above.parent())
                    if (const auto* place = above.template get<components::Transform>())
                        between = place->to_matrix() * between;
                transform = components::Transform::from_matrix(between.inversed() * pose->joints[*joint]);
            });
    }

    void update(ecs::World& world, const resources::ResourceManager& resources, const f32 delta_time) {
        give_poses(world);
        world.each<components::Animator, Pose>([&](const ecs::Entity&, auto& animator, auto& pose) {
            pose.rig = animator.rig;
            const auto* rig = resources.get(animator.rig);
            if (!rig) {
                pose.joints.clear();
                return;
            }
            change_clip(animator, pose, delta_time);
            advance(*rig, animator, pose, delta_time);
            pose.joints = joints_of(*rig, pose);
        });
        follow_joints(world, resources);
    }

    PosedBy pose_above(ecs::Entity entity) {
        for (; entity.is_valid(); entity = entity.parent())
            if (const auto* pose = entity.get<Pose>())
                return {entity, pose};
        return {};
    }
} // namespace star::animation
