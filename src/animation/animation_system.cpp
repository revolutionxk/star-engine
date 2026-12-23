#include "star/animation/animation_system.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "star/animation/components/animator.hpp"
#include "star/animation/components/attachment.hpp"
#include "star/animation/graph_player.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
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

    static void place_joints(const resources::Rig& rig, Pose& pose) {
        auto result = rig.rest_pose();
        pose.morphs = rig.rest_morphs();
        const auto add = [&](const FadingClip& clip, const f32 weight) {
            auto layer = rig.rest_pose();
            auto morphs = rig.rest_morphs();
            if (const auto* found = rig.clip(clip.name)) {
                found->sample(clip.time, layer);
                found->sample_morphs(clip.time, morphs);
            }
            for (std::size_t i = 0; i < morphs.size(); ++i)
                pose.morphs[i] += (morphs[i] - pose.morphs[i]) * weight;
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = resources::blend(result[i], layer[i], weight);
        };
        for (std::size_t i = 0; i < pose.fading.size(); ++i)
            add(pose.fading[i], i == 0 ? 1.0f : pose.fading[i].weight);
        add(pose.current, pose.fading.empty() ? 1.0f : pose.current.weight);
        pose.joints = rig.place(result);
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

    std::shared_ptr<const ClipShelf> AnimationSystem::shelf_for(const GraphSource& source,
                                                                resources::ResourceManager& resources) {
        if (const auto it = std::ranges::find(m_shelves, source, &Shelf::source); it != m_shelves.end())
            return it->clips;

        auto shelf = std::make_shared<ClipShelf>();
        const auto& rig = *resources.get(source.rig);
        for (const auto& clip : rig.clips)
            shelf->clips.push_back(&clip);
        for (const auto& more : resources.get(source.graph)->more_clips) {
            if (const auto other = resources.load_rig(more))
                shelf->borrow(*resources.get(*other), rig);
            else
                STAR_LOG_WARN(LogCategory::Resources, "The clips of {} were not found. {}", more.name,
                              describe(other.error()));
        }
        std::erase_if(m_shelves, [&](const Shelf& old) {
            return !resources.get(old.source.graph) || !resources.get(old.source.rig) ||
                   (old.source.graph == source.graph && old.source.rig == source.rig);
        });
        m_shelves.push_back({source, shelf});
        return shelf;
    }

    GraphPlayer* AnimationSystem::player_of(ecs::Entity entity, resources::ResourceManager& resources) {
        const auto* animator = entity.is_valid() ? entity.get<components::Animator>() : nullptr;
        const auto* graph = animator ? resources.get(animator->graph) : nullptr;
        const auto* rig = animator ? resources.get(animator->rig) : nullptr;
        if (!graph || !rig) {
            if (auto* pose = entity.is_valid() ? entity.get_mut<Pose>() : nullptr)
                pose->player.reset();
            return nullptr;
        }

        const GraphSource source{animator->graph, animator->rig, graph->revision};
        if (!entity.has<Pose>())
            entity.add<Pose>();
        auto& pose = *entity.get_mut<Pose>();
        if (!pose.player || pose.source != source) {
            auto player = std::make_shared<GraphPlayer>(*graph, *rig, shelf_for(source, resources));
            if (pose.player && pose.source.graph == source.graph && pose.source.rig == source.rig)
                player->carry_on_from(*pose.player);
            pose.player = std::move(player);
            pose.source = source;
        }
        return pose.player.get();
    }

    void AnimationSystem::animate(const ecs::Entity& entity, resources::ResourceManager& resources,
                                  const f32 delta_time) {
        auto* player = player_of(entity, resources);
        auto& animator = *entity.get_mut<components::Animator>();
        auto& pose = *entity.get_mut<Pose>();
        pose.rig = animator.rig;
        const auto* rig = resources.get(animator.rig);
        if (!rig) {
            pose.joints.clear();
            pose.morphs.clear();
            return;
        }
        if (!player) {
            change_clip(animator, pose, delta_time);
            advance(*rig, animator, pose, delta_time);
            place_joints(*rig, pose);
            return;
        }
        player->update(*rig, ecs::world_matrix(entity), animator.is_playing ? delta_time * animator.speed : 0.0f);
        pose.joints = rig->place(player->sample().joints);
        pose.morphs = player->sample().morphs;
        for (auto& name : player->take_events())
            m_events.push_back({entity, std::move(name)});
    }

    void AnimationSystem::update(ecs::World& world, resources::ResourceManager& resources, const f32 delta_time,
                                 const ChangePose& change_pose) {
        give_poses(world);
        world.each<const components::Animator, Pose>([&](const ecs::Entity& entity, const auto&, auto& pose) {
            animate(entity, resources, delta_time);
            if (const auto* rig = resources.get(pose.rig); rig && change_pose)
                change_pose(entity, *rig, pose.joints);
        });
        follow_joints(world, resources);
    }

    void AnimationSystem::preview(ecs::Entity entity, resources::ResourceManager& resources, const f32 delta_time) {
        if (player_of(entity, resources))
            animate(entity, resources, delta_time);
    }

    void AnimationSystem::rewind(ecs::World& world) {
        world.each<Pose>([](const ecs::Entity&, auto& pose) { pose.player.reset(); });
        m_events.clear();
    }

    std::vector<AnimationEvent> AnimationSystem::take_events() {
        return std::exchange(m_events, {});
    }

    PosedBy pose_above(ecs::Entity entity) {
        for (; entity.is_valid(); entity = entity.parent())
            if (const auto* pose = entity.get<Pose>())
                return {entity, pose};
        return {};
    }
} // namespace star::animation
