#pragma once

#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Rig;
} // namespace star::resources

namespace star::animation {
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
    };

    struct PosedBy {
        ecs::Entity entity;
        const Pose* pose{nullptr};
    };

    [[nodiscard]] PosedBy pose_above(ecs::Entity entity);
} // namespace star::animation
