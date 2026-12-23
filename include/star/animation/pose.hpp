#pragma once

#include <memory>
#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct AnimationGraph;
    struct Rig;
} // namespace star::resources

namespace star::animation {
    class GraphPlayer;

    struct GraphSource {
        Handle<resources::AnimationGraph> graph;
        Handle<resources::Rig> rig;
        u32 revision{0};

        bool operator==(const GraphSource&) const = default;
    };

    struct FadingClip {
        std::string name;
        f32 time{0.0f};
        f32 weight{1.0f};
        bool loops{true};
    };

    struct Pose {
        Handle<resources::Rig> rig;
        FadingClip current;
        std::vector<FadingClip> fading;
        std::vector<Matrix4> joints;
        std::vector<f32> morphs;
        std::shared_ptr<GraphPlayer> player;
        GraphSource source;
    };

    struct PosedBy {
        ecs::Entity entity;
        const Pose* pose{nullptr};
    };

    [[nodiscard]] PosedBy pose_above(ecs::Entity entity);
} // namespace star::animation
