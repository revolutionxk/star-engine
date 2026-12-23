#include <algorithm>
#include <cmath>
#include <numeric>

#include "pose_nodes.hpp"

namespace star::animation {
    class WeightedPlay : public PoseNode {
      public:
        WeightedPlay(const u64 path, std::vector<std::unique_ptr<PoseNode>> inputs, const bool in_step)
            : PoseNode(path), m_inputs(std::move(inputs)), m_weights(m_inputs.size(), 0.0f), m_in_step(in_step) {}

        void start(const PoseFrame& frame, const f32 phase) override {
            m_phase = phase;
            weigh(frame, m_weights);
            for (const auto& input : m_inputs)
                if (input)
                    input->start(frame, phase);
        }

        void advance(PoseFrame& frame, const PoseStep& step) override {
            weigh(frame, m_weights);
            auto own = step;
            if (m_in_step || step.phase) {
                const f32 cycle = seconds(frame);
                m_phase = step.phase.value_or(cycle > 0.0f ? m_phase + step.dt / cycle : 0.0f);
                m_phase -= std::floor(m_phase);
                own.phase = m_phase;
            }
            for (std::size_t i = 0; i < m_inputs.size(); ++i)
                if (m_inputs[i] && m_weights[i] > 0.0f) {
                    own.weight = step.weight * m_weights[i];
                    m_inputs[i]->advance(frame, own);
                }
            show(frame, step.weight, m_phase);
        }

        void write(const PoseFrame& frame, PoseSample& out) const override {
            f32 total = 0.0f;
            PoseSample other;
            for (std::size_t i = 0; i < m_inputs.size(); ++i) {
                if (m_weights[i] <= 0.0f)
                    continue;
                auto& target = total > 0.0f ? other : out;
                if (m_inputs[i])
                    m_inputs[i]->write(frame, target);
                else
                    rest(frame.rig, target);
                total += m_weights[i];
                if (&target == &other)
                    blend_into(out, other, m_weights[i] / total);
            }
            if (total <= 0.0f)
                rest(frame.rig, out);
        }

        void take_over(const PoseNode& before) override {
            if (const auto* old = dynamic_cast<const WeightedPlay*>(&before))
                m_phase = old->m_phase;
        }

        [[nodiscard]] f32 seconds(const PoseFrame& frame) const override {
            f32 total = 0.0f;
            f32 weight = 0.0f;
            for (std::size_t i = 0; i < m_inputs.size(); ++i)
                if (const f32 length = m_inputs[i] && m_weights[i] > 0.0f ? m_inputs[i]->seconds(frame) : 0.0f;
                    length > 0.0f) {
                    total += length * m_weights[i];
                    weight += m_weights[i];
                }
            return weight > 0.0f ? total / weight : 0.0f;
        }

        [[nodiscard]] f32 seconds_left(const PoseFrame& frame) const override {
            if (m_in_step)
                return (1.0f - m_phase) * seconds(frame);
            const auto* input = strongest();
            return input ? input->seconds_left(frame) : 0.0f;
        }

        [[nodiscard]] f32 phase(const PoseFrame& frame) const override {
            const auto* input = strongest();
            return m_in_step || !input ? m_phase : input->phase(frame);
        }

        [[nodiscard]] std::string state() const override {
            const auto* input = strongest();
            return input ? input->state() : std::string{};
        }

      protected:
        virtual void weigh(const PoseFrame& frame, std::vector<f32>& weights) const = 0;

      private:
        [[nodiscard]] const PoseNode* strongest() const {
            const auto it = std::ranges::max_element(m_weights);
            return it != m_weights.end() ? m_inputs[static_cast<std::size_t>(it - m_weights.begin())].get() : nullptr;
        }

        std::vector<std::unique_ptr<PoseNode>> m_inputs;
        std::vector<f32> m_weights;
        bool m_in_step;
        f32 m_phase{0.0f};
    };

    class LineBlendPlay final : public WeightedPlay {
      public:
        LineBlendPlay(const u64 path, const resources::BlendNode& node, std::vector<std::unique_ptr<PoseNode>> inputs,
                      const PoseNodeMaker& maker)
            : WeightedPlay(path, std::move(inputs), node.in_step), m_parameter(maker.parameter(node.parameter)),
              m_points(node.points), m_order(node.points.size()) {
            std::iota(m_order.begin(), m_order.end(), std::size_t{0});
            std::ranges::sort(m_order, {}, [this](const std::size_t i) { return m_points[i]; });
        }

      protected:
        void weigh(const PoseFrame& frame, std::vector<f32>& weights) const override {
            std::ranges::fill(weights, 0.0f);
            if (m_order.empty())
                return;
            const f32 value = frame.number(m_parameter, 0.0f);
            const auto after = std::ranges::find_if(m_order, [&](const std::size_t i) { return m_points[i] >= value; });
            if (after == m_order.begin() || after == m_order.end()) {
                weights[after == m_order.end() ? m_order.back() : m_order.front()] = 1.0f;
                return;
            }
            const auto before = *(after - 1);
            const f32 amount = (value - m_points[before]) / std::max(m_points[*after] - m_points[before], 1e-6f);
            weights[before] = 1.0f - amount;
            weights[*after] += amount;
        }

      private:
        i32 m_parameter;
        std::vector<f32> m_points;
        std::vector<std::size_t> m_order;
    };

    class PlaneBlendPlay final : public WeightedPlay {
      public:
        PlaneBlendPlay(const u64 path, const resources::PlaneBlendNode& node,
                       std::vector<std::unique_ptr<PoseNode>> inputs, const PoseNodeMaker& maker)
            : WeightedPlay(path, std::move(inputs), node.in_step), m_x(maker.parameter(node.x)),
              m_y(maker.parameter(node.y)), m_points(node.points) {}

      protected:
        void weigh(const PoseFrame& frame, std::vector<f32>& weights) const override {
            const Vector2 place{frame.number(m_x, 0.0f), frame.number(m_y, 0.0f)};
            f32 total = 0.0f;
            for (std::size_t i = 0; i < m_points.size(); ++i) {
                const Vector2 from = place - m_points[i];
                f32 weight = 1.0f;
                for (std::size_t k = 0; k < m_points.size(); ++k) {
                    const Vector2 way = m_points[k] - m_points[i];
                    if (const f32 squared = way.dot(way); k != i && squared > 0.0f)
                        weight = std::min(weight, std::clamp(1.0f - from.dot(way) / squared, 0.0f, 1.0f));
                }
                weights[i] = weight;
                total += weight;
            }
            for (f32& weight : weights)
                weight = total > 0.0f ? weight / total : 0.0f;
        }

      private:
        i32 m_x;
        i32 m_y;
        std::vector<Vector2> m_points;
    };

    class LayerPlay final : public PoseNode {
      public:
        LayerPlay(const u64 path, const resources::LayerNode& node, std::vector<std::unique_ptr<PoseNode>> inputs,
                  const PoseNodeMaker& maker)
            : PoseNode(path), m_body(std::move(inputs[0])), m_layer(std::move(inputs[1])), m_weight(node.weight),
              m_weight_by(maker.parameter(node.weight_by)), m_adds(node.adds) {
            const auto& joints = maker.rig().joints;
            const i32 top = maker.joint(node.joint);
            std::vector<i32> depth(joints.size(), -1);
            for (std::size_t i = 0; i < joints.size(); ++i) {
                const i32 parent = joints[i].parent;
                if (static_cast<i32>(i) == top)
                    depth[i] = 0;
                else if (parent >= 0 && depth[static_cast<std::size_t>(parent)] >= 0)
                    depth[i] = depth[static_cast<std::size_t>(parent)] + 1;
                m_mask.push_back(top < 0
                                     ? (node.joint.empty() ? 1.0f : 0.0f)
                                     : std::clamp(static_cast<f32>(depth[i] + 1) / (node.softness + 1.0f), 0.0f, 1.0f));
            }
        }

        void start(const PoseFrame& frame, const f32 phase) override {
            if (m_body)
                m_body->start(frame, phase);
            if (m_layer)
                m_layer->start(frame, 0.0f);
        }

        void advance(PoseFrame& frame, const PoseStep& step) override {
            m_strength = std::clamp(m_weight * frame.number(m_weight_by), 0.0f, 1.0f);
            if (m_body)
                m_body->advance(frame, step);
            if (m_layer)
                m_layer->advance(frame, {.dt = step.dt, .weight = step.weight * m_strength});
            show(frame, step.weight, 0.0f);
        }

        void write(const PoseFrame& frame, PoseSample& out) const override {
            if (m_body)
                m_body->write(frame, out);
            else
                rest(frame.rig, out);
            if (!m_layer || m_strength <= 0.0f)
                return;
            PoseSample layer;
            m_layer->write(frame, layer);
            const auto rest_morphs = frame.rig.rest_morphs();
            for (std::size_t i = 0; i < out.morphs.size(); ++i)
                out.morphs[i] +=
                    (layer.morphs[i] - (m_adds ? rest_morphs[i] : out.morphs[i])) * m_strength * layer.presence;
            for (std::size_t i = 0; i < out.joints.size(); ++i) {
                const f32 amount = m_strength * layer.presence * m_mask[i];
                if (amount <= 0.0f)
                    continue;
                out.joints[i] = resources::blend(
                    out.joints[i],
                    m_adds ? added(out.joints[i], layer.joints[i], frame.rig.joints[i].rest) : layer.joints[i], amount);
            }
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

      private:
        [[nodiscard]] static resources::JointPose
        added(const resources::JointPose& body, const resources::JointPose& layer, const resources::JointPose& rest) {
            return {body.position + (layer.position - rest.position),
                    (body.rotation * (rest.rotation.conjugate() * layer.rotation)).normalized(), body.scale};
        }

        std::unique_ptr<PoseNode> m_body;
        std::unique_ptr<PoseNode> m_layer;
        std::vector<f32> m_mask;
        f32 m_weight;
        i32 m_weight_by;
        bool m_adds;
        f32 m_strength{0.0f};
    };

    std::unique_ptr<PoseNode> make_blend(const u64 path, const resources::BlendNode& node,
                                         std::vector<std::unique_ptr<PoseNode>> inputs, const PoseNodeMaker& maker) {
        return std::make_unique<LineBlendPlay>(path, node, std::move(inputs), maker);
    }

    std::unique_ptr<PoseNode> make_plane_blend(const u64 path, const resources::PlaneBlendNode& node,
                                               std::vector<std::unique_ptr<PoseNode>> inputs,
                                               const PoseNodeMaker& maker) {
        return std::make_unique<PlaneBlendPlay>(path, node, std::move(inputs), maker);
    }

    std::unique_ptr<PoseNode> make_layer(const u64 path, const resources::LayerNode& node,
                                         std::vector<std::unique_ptr<PoseNode>> inputs, const PoseNodeMaker& maker) {
        return std::make_unique<LayerPlay>(path, node, std::move(inputs), maker);
    }
} // namespace star::animation
