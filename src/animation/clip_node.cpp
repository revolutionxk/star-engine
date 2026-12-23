#include <algorithm>
#include <cmath>

#include "pose_nodes.hpp"

namespace star::animation {
    constexpr f32 HEARD_ABOVE = 0.5f;

    class ClipPlay final : public PoseNode {
      public:
        ClipPlay(const u64 path, const resources::ClipNode& node, const PoseNodeMaker& maker)
            : PoseNode(path), m_clip(maker.clip(node.clip)), m_speed(node.speed),
              m_speed_by(maker.parameter(node.speed_by)), m_loops(node.loops), m_events(maker.events_of(node.clip)) {
            if (node.moves_the_root && m_clip)
                find_root(maker.rig());
        }

        void start(const PoseFrame&, const f32 phase) override {
            m_time = phase * length();
            m_travel = {};
        }

        void advance(PoseFrame& frame, const PoseStep& step) override {
            const f32 before = m_time;
            f32 moved = step.dt * speed(frame);
            if (step.phase) {
                m_time = *step.phase * length();
                moved = m_time - before;
                if (moved < -0.5f * length())
                    moved += length();
            } else {
                m_time = placed(m_time + moved);
            }
            m_travel = travel(before, moved);
            if (step.weight > HEARD_ABOVE)
                hear(frame, before, moved);
            show(frame, step.weight, length() > 0.0f ? m_time / length() : 0.0f);
        }

        void write(const PoseFrame& frame, PoseSample& out) const override {
            rest(frame.rig, out);
            if (!m_clip)
                return;
            m_clip->sample(m_time, out.joints);
            m_clip->sample_morphs(m_time, out.morphs);
            out.travel = m_travel;
            if (m_root) {
                auto& position = out.joints[m_root->joint].position;
                position = position - m_root->from_model.transform_direction(ground(m_time) - ground(0.0f));
            }
        }

        void take_over(const PoseNode& before) override {
            if (const auto* old = dynamic_cast<const ClipPlay*>(&before);
                old && m_clip && old->m_clip && old->m_clip->name == m_clip->name)
                m_time = old->m_time;
        }

        [[nodiscard]] f32 seconds(const PoseFrame& frame) const override {
            return length() / std::max(std::abs(speed(frame)), 1e-3f);
        }

        [[nodiscard]] f32 seconds_left(const PoseFrame& frame) const override {
            const f32 now = speed(frame);
            return (now < 0.0f ? m_time : length() - m_time) / std::max(std::abs(now), 1e-3f);
        }

        [[nodiscard]] f32 phase(const PoseFrame&) const override {
            return length() > 0.0f ? m_time / length() : 0.0f;
        }

      private:
        struct Root {
            u32 joint;
            const resources::JointTrack* track;
            Matrix4 to_model;
            Matrix4 from_model;
        };

        void find_root(const resources::Rig& rig) {
            const resources::JointTrack* first = nullptr;
            for (const auto& track : m_clip->tracks)
                if (track.positions.size() > 1 && (!first || track.joint < first->joint))
                    first = &track;
            if (!first)
                return;
            const i32 parent = rig.joints[first->joint].parent;
            const auto places = rig.place(rig.rest_pose());
            const auto to_model = parent >= 0 ? places[static_cast<std::size_t>(parent)] : Matrix4::identity();
            m_root = Root{first->joint, first, to_model, to_model.inversed()};
        }

        [[nodiscard]] f32 length() const {
            return m_clip ? m_clip->seconds : 0.0f;
        }

        [[nodiscard]] f32 speed(const PoseFrame& frame) const {
            return m_speed * frame.number(m_speed_by);
        }

        [[nodiscard]] f32 placed(const f32 time) const {
            if (length() <= 0.0f)
                return 0.0f;
            if (!m_loops)
                return std::clamp(time, 0.0f, length());
            const f32 rest = std::fmod(time, length());
            return rest < 0.0f ? rest + length() : rest;
        }

        [[nodiscard]] Vector3 ground(const f32 time) const {
            const auto& frames = m_root->track->positions;
            const f32 place = std::clamp(time / length(), 0.0f, 1.0f) * static_cast<f32>(frames.size() - 1);
            const auto frame = std::min(static_cast<std::size_t>(place), frames.size() - 2);
            const Vector3 position =
                frames[frame] + (frames[frame + 1] - frames[frame]) * (place - static_cast<f32>(frame));
            const Vector3 in_model = m_root->to_model.transform_direction(position);
            return {in_model.x, 0.0f, in_model.z};
        }

        [[nodiscard]] Vector3 travel(const f32 before, const f32 moved) const {
            if (!m_root || length() <= 0.0f)
                return {};
            const Vector3 whole = ground(length()) - ground(0.0f);
            Vector3 way = ground(m_time) - ground(before);
            if (moved > 0.0f && m_time < before)
                way += whole;
            else if (moved < 0.0f && m_time > before)
                way -= whole;
            return way;
        }

        void hear(PoseFrame& frame, const f32 before, const f32 moved) const {
            for (const auto& [time, name] : m_events) {
                const bool is_ahead = moved >= 0.0f;
                const bool has_wrapped = is_ahead ? m_time < before : m_time > before;
                const f32 low = is_ahead ? before : m_time;
                const f32 high = is_ahead ? m_time : before;
                const bool is_last = !m_loops && time >= high && high >= length() && low < high;
                if (is_last || (has_wrapped ? time >= low || time < high : time >= low && time < high))
                    frame.events.push_back(name);
            }
        }

        const resources::Clip* m_clip;
        f32 m_speed;
        i32 m_speed_by;
        bool m_loops;
        std::vector<std::pair<f32, std::string>> m_events;
        std::optional<Root> m_root;
        f32 m_time{0.0f};
        Vector3 m_travel;
    };

    std::unique_ptr<PoseNode> make_clip(const u64 path, const resources::ClipNode& node, const PoseNodeMaker& maker) {
        return std::make_unique<ClipPlay>(path, node, maker);
    }
} // namespace star::animation
