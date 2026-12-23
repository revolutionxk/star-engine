#include <algorithm>
#include <cmath>

#include "pose_nodes.hpp"

namespace star::animation {
    constexpr f32 TINY = 1e-4f;

    static Quaternion turn_between(const Vector3& from, const Vector3& to) {
        const Vector3 axis = from.cross(to);
        const f32 angle = std::atan2(axis.length(), from.dot(to));
        if (axis.length() > TINY)
            return {axis.normalized(), angle};
        if (from.dot(to) > 0.0f)
            return Quaternion::identity();
        const Vector3 side = from.cross(std::abs(from.y) < 0.9f ? Vector3::up() : Vector3::right());
        return {side.cross(from).normalized(), angle};
    }

    static Quaternion part_of(const Quaternion& turn, const f32 share) {
        return Quaternion::identity().slerp(turn, share).normalized();
    }

    static f32 angle_of(const f32 cosine) {
        return std::acos(std::clamp(cosine, -1.0f, 1.0f));
    }

    static Matrix4 place_of(const resources::Rig& rig, const std::vector<resources::JointPose>& pose, i32 joint) {
        Matrix4 place = Matrix4::identity();
        for (; joint >= 0; joint = rig.joints[static_cast<std::size_t>(joint)].parent) {
            const auto& [position, rotation, scale] = pose[static_cast<std::size_t>(joint)];
            place = Matrix4::translate(position) * Matrix4::from_quaternion(rotation) * Matrix4::scale(scale) * place;
        }
        return place;
    }

    static Vector3 origin_of(const Matrix4& place) {
        return {place.m[12], place.m[13], place.m[14]};
    }

    static Quaternion turn_of(const Matrix4& place) {
        return place.decompose().rotation;
    }

    class PassingNode : public PoseNode {
      public:
        PassingNode(const u64 path, std::unique_ptr<PoseNode> body, const f32 weight, const i32 weight_by,
                    const i32 target)
            : PoseNode(path), m_body(std::move(body)), m_target(target), m_weight(weight), m_weight_by(weight_by) {}

        void start(const PoseFrame& frame, const f32 phase) override {
            if (m_body)
                m_body->start(frame, phase);
        }

        void advance(PoseFrame& frame, const PoseStep& step) override {
            if (m_body)
                m_body->advance(frame, step);
            show(frame, step.weight * strength(frame), 0.0f);
        }

        void write(const PoseFrame& frame, PoseSample& out) const override {
            if (m_body)
                m_body->write(frame, out);
            else
                rest(frame.rig, out);
            if (const f32 weight = strength(frame); weight > 0.0f && m_target >= 0)
                bend(frame,
                     frame.to_model.transform_point(frame.values[static_cast<std::size_t>(m_target)].shown_point),
                     weight, out.joints);
        }

        void take_over(const PoseNode&) override {}

        [[nodiscard]] f32 seconds(const PoseFrame& frame) const override {
            return m_body ? m_body->seconds(frame) : 0.0f;
        }

        [[nodiscard]] f32 seconds_left(const PoseFrame& frame) const override {
            return m_body ? m_body->seconds_left(frame) : 0.0f;
        }

        [[nodiscard]] f32 phase(const PoseFrame& frame) const override {
            return m_body ? m_body->phase(frame) : 0.0f;
        }

        [[nodiscard]] std::string state() const override {
            return m_body ? m_body->state() : std::string{};
        }

      protected:
        virtual void bend(const PoseFrame& frame, const Vector3& target, f32 weight,
                          std::vector<resources::JointPose>& pose) const = 0;

      private:
        [[nodiscard]] f32 strength(const PoseFrame& frame) const {
            return std::clamp(m_weight * frame.number(m_weight_by), 0.0f, 1.0f);
        }

        std::unique_ptr<PoseNode> m_body;
        i32 m_target;
        f32 m_weight;
        i32 m_weight_by;
    };

    class LookPlay final : public PassingNode {
      public:
        LookPlay(const u64 path, const resources::LookNode& node, std::unique_ptr<PoseNode> body,
                 const PoseNodeMaker& maker)
            : PassingNode(path, std::move(body), node.weight, maker.parameter(node.weight_by),
                          maker.parameter(node.target)),
              m_forward(node.forward.normalized()), m_most(radians(node.most)) {
            const auto& rig = maker.rig();
            m_joint = maker.joint(node.joint);
            for (i32 joint = m_joint;
                 joint >= 0 && m_chain.size() < static_cast<std::size_t>(std::max(node.joints, 1.0f));
                 joint = rig.joints[static_cast<std::size_t>(joint)].parent)
                m_chain.push_back(joint);
            std::ranges::reverse(m_chain);
            m_rest_turn = turn_of(place_of(rig, rig.rest_pose(), m_joint)).conjugate();
        }

      protected:
        void bend(const PoseFrame& frame, const Vector3& target, const f32 weight,
                  std::vector<resources::JointPose>& pose) const override {
            if (m_joint < 0)
                return;
            const Matrix4 place = place_of(frame.rig, pose, m_joint);
            const Vector3 way = target - origin_of(place);
            if (way.length() < TINY)
                return;
            const Vector3 facing = turn_of(place) * m_rest_turn * m_forward;
            const f32 angle = angle_of(facing.normalized().dot(way.normalized()));
            const f32 share = weight * (angle > m_most ? m_most / angle : 1.0f) / static_cast<f32>(m_chain.size());
            const Quaternion turn = part_of(turn_between(facing.normalized(), way.normalized()), share);
            for (const i32 joint : m_chain) {
                const i32 parent = frame.rig.joints[static_cast<std::size_t>(joint)].parent;
                const Quaternion above = turn_of(place_of(frame.rig, pose, parent));
                auto& rotation = pose[static_cast<std::size_t>(joint)].rotation;
                rotation = (above.conjugate() * turn * above * rotation).normalized();
            }
        }

      private:
        i32 m_joint{-1};
        std::vector<i32> m_chain;
        Quaternion m_rest_turn;
        Vector3 m_forward;
        f32 m_most;
    };

    class ReachPlay final : public PassingNode {
      public:
        ReachPlay(const u64 path, const resources::ReachNode& node, std::unique_ptr<PoseNode> body,
                  const PoseNodeMaker& maker)
            : PassingNode(path, std::move(body), node.weight, maker.parameter(node.weight_by),
                          maker.parameter(node.target)),
              m_end(maker.joint(node.joint)) {
            const auto parent_of = [&maker](const i32 joint) {
                return joint >= 0 ? maker.rig().joints[static_cast<std::size_t>(joint)].parent : -1;
            };
            m_middle = parent_of(m_end);
            m_top = parent_of(m_middle);
        }

      protected:
        void bend(const PoseFrame& frame, const Vector3& target, const f32 weight,
                  std::vector<resources::JointPose>& pose) const override {
            if (m_top < 0)
                return;
            const Matrix4 top = place_of(frame.rig, pose, m_top);
            const Matrix4 middle = place_of(frame.rig, pose, m_middle);
            const Matrix4 end = place_of(frame.rig, pose, m_end);
            const Vector3 a = origin_of(top), b = origin_of(middle), c = origin_of(end);
            const Vector3 goal = c + (target - c) * weight;

            const f32 upper = (b - a).length();
            const f32 lower = (c - b).length();
            const f32 reach = std::clamp((goal - a).length(), std::abs(upper - lower) + TINY, upper + lower - TINY);
            if (upper < TINY || lower < TINY || (c - a).length() < TINY)
                return;

            const Vector3 axis_now = (c - a).cross(b - a);
            const Vector3 axis = axis_now.length() > TINY ? axis_now.normalized() : turn_of(middle) * Vector3::right();
            const f32 top_now = angle_of((c - a).normalized().dot((b - a).normalized()));
            const f32 middle_now = angle_of((a - b).normalized().dot((c - b).normalized()));
            const f32 top_then = angle_of((upper * upper + reach * reach - lower * lower) / (2.0f * upper * reach));
            const f32 middle_then = angle_of((upper * upper + lower * lower - reach * reach) / (2.0f * upper * lower));

            const Quaternion swing = turn_between((c - a).normalized(), (goal - a).normalized());
            const Quaternion top_turn = swing * Quaternion{axis, top_then - top_now};
            const Quaternion new_top = top_turn * turn_of(top);
            const Quaternion new_middle = top_turn * Quaternion{axis, middle_then - middle_now} * turn_of(middle);
            const Quaternion above =
                turn_of(place_of(frame.rig, pose, frame.rig.joints[static_cast<std::size_t>(m_top)].parent));
            pose[static_cast<std::size_t>(m_top)].rotation = (above.conjugate() * new_top).normalized();
            pose[static_cast<std::size_t>(m_middle)].rotation = (new_top.conjugate() * new_middle).normalized();
            pose[static_cast<std::size_t>(m_end)].rotation = (new_middle.conjugate() * turn_of(end)).normalized();
        }

      private:
        i32 m_end;
        i32 m_middle{-1};
        i32 m_top{-1};
    };

    std::unique_ptr<PoseNode> make_look(const u64 path, const resources::LookNode& node,
                                        std::vector<std::unique_ptr<PoseNode>> inputs, const PoseNodeMaker& maker) {
        return std::make_unique<LookPlay>(path, node, std::move(inputs[0]), maker);
    }

    std::unique_ptr<PoseNode> make_reach(const u64 path, const resources::ReachNode& node,
                                         std::vector<std::unique_ptr<PoseNode>> inputs, const PoseNodeMaker& maker) {
        return std::make_unique<ReachPlay>(path, node, std::move(inputs[0]), maker);
    }
} // namespace star::animation
