#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    using JointPose = math::Placement<f32>;

    struct Joint {
        std::string name;
        i32 parent{-1};
        JointPose rest{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};
    };

    struct JointTrack {
        u32 joint{0};
        std::vector<Vector3> positions;
        std::vector<Quaternion> rotations;
        std::vector<Vector3> scales;
    };

    struct MorphTrack {
        u32 morph{0};
        std::vector<f32> weights;
    };

    struct Clip {
        std::string name;
        f32 seconds{0.0f};
        u32 frame_count{1};
        std::vector<JointTrack> tracks;
        std::vector<MorphTrack> morph_tracks;

        void sample(f32 time, std::vector<JointPose>& pose) const;
        void sample_morphs(f32 time, std::vector<f32>& weights) const;
    };

    struct RigMorph {
        std::string name;
        f32 rest{0.0f};
    };

    struct Rig {
        std::string name;
        std::vector<Joint> joints;
        std::vector<RigMorph> morphs;
        std::vector<Clip> clips;

        [[nodiscard]] const Clip* clip(std::string_view name) const;
        [[nodiscard]] std::optional<u32> joint(std::string_view name) const;
        [[nodiscard]] std::optional<u32> morph(std::string_view name) const;
        [[nodiscard]] std::vector<JointPose> rest_pose() const;
        [[nodiscard]] std::vector<f32> rest_morphs() const;
        [[nodiscard]] std::vector<Matrix4> place(const std::vector<JointPose>& pose) const;
    };

    [[nodiscard]] JointPose blend(const JointPose& a, const JointPose& b, f32 amount);
} // namespace star::resources
