#include "star/resources/rig/rig.hpp"

#include <algorithm>
#include <cmath>

namespace star::resources {
    static f32 mix(const f32 a, const f32 b, const f32 amount) {
        return a + (b - a) * amount;
    }

    static Vector3 mix(const Vector3& a, const Vector3& b, const f32 amount) {
        return a + (b - a) * amount;
    }

    static Quaternion mix(const Quaternion& a, const Quaternion& b, const f32 amount) {
        const f32 sign = a.dot(b) < 0.0f ? -1.0f : 1.0f;
        return (a * (1.0f - amount) + b * (amount * sign)).normalized();
    }

    template<typename T>
    static void read(const std::vector<T>& frames, const u32 frame, const f32 amount, T& value) {
        if (frames.size() == 1)
            value = frames.front();
        else if (!frames.empty())
            value = mix(frames[frame], frames[std::min<std::size_t>(frame + 1, frames.size() - 1)], amount);
    }

    JointPose blend(const JointPose& a, const JointPose& b, const f32 amount) {
        return {mix(a.position, b.position, amount), mix(a.rotation, b.rotation, amount),
                mix(a.scale, b.scale, amount)};
    }

    struct FramePlace {
        u32 frame{0};
        f32 amount{0.0f};
    };

    static FramePlace place_in(const Clip& clip, const f32 time) {
        const f32 last = static_cast<f32>(clip.frame_count - 1);
        const f32 place = clip.seconds > 0.0f ? std::clamp(time / clip.seconds, 0.0f, 1.0f) * last : 0.0f;
        return {static_cast<u32>(place), place - std::floor(place)};
    }

    void Clip::sample_morphs(const f32 time, std::vector<f32>& weights) const {
        const auto [frame, amount] = place_in(*this, time);
        for (const auto& track : morph_tracks)
            read(track.weights, frame, amount, weights[track.morph]);
    }

    void Clip::sample(const f32 time, std::vector<JointPose>& pose) const {
        const auto [frame, amount] = place_in(*this, time);
        for (const auto& track : tracks) {
            auto& joint = pose[track.joint];
            read(track.positions, frame, amount, joint.position);
            read(track.rotations, frame, amount, joint.rotation);
            read(track.scales, frame, amount, joint.scale);
        }
    }

    const Clip* Rig::clip(const std::string_view wanted) const {
        const auto it = std::ranges::find(clips, wanted, &Clip::name);
        return it != clips.end() ? &*it : nullptr;
    }

    std::optional<u32> Rig::joint(const std::string_view wanted) const {
        const auto it = std::ranges::find(joints, wanted, &Joint::name);
        return it != joints.end() ? std::optional{static_cast<u32>(it - joints.begin())} : std::nullopt;
    }

    std::optional<u32> Rig::morph(const std::string_view wanted) const {
        const auto it = std::ranges::find(morphs, wanted, &RigMorph::name);
        return it != morphs.end() ? std::optional{static_cast<u32>(it - morphs.begin())} : std::nullopt;
    }

    std::vector<f32> Rig::rest_morphs() const {
        std::vector<f32> weights;
        for (const auto& morph : morphs)
            weights.push_back(morph.rest);
        return weights;
    }

    std::vector<JointPose> Rig::rest_pose() const {
        std::vector<JointPose> pose;
        pose.reserve(joints.size());
        for (const auto& joint : joints)
            pose.push_back(joint.rest);
        return pose;
    }

    std::vector<Matrix4> Rig::place(const std::vector<JointPose>& pose) const {
        std::vector<Matrix4> places;
        places.reserve(joints.size());
        for (std::size_t i = 0; i < joints.size(); ++i) {
            const auto& [position, rotation, scale] = pose[i];
            const Matrix4 local =
                Matrix4::translate(position) * Matrix4::from_quaternion(rotation) * Matrix4::scale(scale);
            places.push_back(joints[i].parent < 0 ? local : places[static_cast<std::size_t>(joints[i].parent)] * local);
        }
        return places;
    }
} // namespace star::resources
