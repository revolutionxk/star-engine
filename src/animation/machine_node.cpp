#include <algorithm>

#include "pose_nodes.hpp"

namespace star::animation {
    using resources::GraphCondition;
    using resources::GraphParameter;
    using resources::GraphTransition;

    class MachinePlay final : public PoseNode {
      public:
        MachinePlay(const u64 path, const resources::MachineNode& node, std::vector<std::unique_ptr<PoseNode>> states,
                    const PoseNodeMaker& maker)
            : PoseNode(path), m_states(std::move(states)), m_start(node.start), m_current(node.start) {
            for (const auto& state : node.states)
                m_names.push_back(state.name);
            for (const auto& transition : node.transitions) {
                Way way{.from = transition.from,
                        .to = static_cast<u32>(transition.to),
                        .seconds = transition.seconds,
                        .waits_for_the_end = transition.waits_for_the_end,
                        .in_step = transition.in_step};
                for (const auto& condition : transition.conditions)
                    way.tests.push_back({maker.parameter(condition.parameter), condition.test, condition.value});
                m_ways.push_back(std::move(way));
            }
        }

        void start(const PoseFrame& frame, const f32 phase) override {
            enter(frame, m_start, phase);
            m_previous.reset();
            m_is_frozen = false;
            m_blend = 1.0f;
        }

        void advance(PoseFrame& frame, const PoseStep& step) override {
            if (m_states.empty())
                return;
            if (const auto* way = open_way(frame))
                go(frame, *way);

            m_blend = m_fade > 0.0f ? std::min(m_blend + step.dt / m_fade, 1.0f) : 1.0f;
            if (m_blend >= 1.0f) {
                m_previous.reset();
                m_is_frozen = false;
            }
            const f32 share = eased();
            if (m_previous)
                advance_state(frame, *m_previous, step.dt, step.weight * (1.0f - share));
            advance_state(frame, m_current, step.dt, step.weight * share);
            show(frame, step.weight, 0.0f);
        }

        void write(const PoseFrame& frame, PoseSample& out) const override {
            if (m_states.empty()) {
                rest(frame.rig, out);
                return;
            }
            if (!m_previous && !m_is_frozen) {
                write_state(frame, m_current, out);
            } else {
                PoseSample next;
                write_state(frame, m_current, next);
                if (m_is_frozen)
                    out = m_frozen;
                else
                    write_state(frame, *m_previous, out);
                const f32 presence = out.presence + (next.presence - out.presence) * eased();
                if (out.presence <= 0.0f)
                    out = std::move(next);
                else if (next.presence > 0.0f)
                    blend_into(out, next, eased());
                out.presence = presence;
            }
            m_last = out;
        }

        void take_over(const PoseNode& before) override {
            const auto* old = dynamic_cast<const MachinePlay*>(&before);
            if (!old || old->m_current >= old->m_names.size())
                return;
            const auto same = std::ranges::find(m_names, old->m_names[old->m_current]);
            if (same != m_names.end())
                m_current = static_cast<u32>(same - m_names.begin());
        }

        [[nodiscard]] f32 seconds(const PoseFrame& frame) const override {
            const auto* state = current();
            return state ? state->seconds(frame) : 0.0f;
        }

        [[nodiscard]] f32 seconds_left(const PoseFrame& frame) const override {
            const auto* state = current();
            return state ? state->seconds_left(frame) : 0.0f;
        }

        [[nodiscard]] f32 phase(const PoseFrame& frame) const override {
            const auto* state = current();
            return state ? state->phase(frame) : 0.0f;
        }

        [[nodiscard]] std::string state() const override {
            if (m_current >= m_names.size())
                return {};
            const auto inside = current() ? current()->state() : std::string{};
            return inside.empty() ? m_names[m_current] : m_names[m_current] + "/" + inside;
        }

      private:
        struct Test {
            i32 parameter;
            GraphCondition::Test kind;
            f32 value;
        };

        struct Way {
            i32 from;
            u32 to;
            f32 seconds;
            bool waits_for_the_end;
            bool in_step;
            std::vector<Test> tests;
        };

        [[nodiscard]] const PoseNode* current() const {
            return m_current < m_states.size() ? m_states[m_current].get() : nullptr;
        }

        [[nodiscard]] f32 eased() const {
            return m_blend * m_blend * (3.0f - 2.0f * m_blend);
        }

        void enter(const PoseFrame& frame, const u32 state, const f32 phase) {
            m_current = state;
            if (state < m_states.size() && m_states[state])
                m_states[state]->start(frame, phase);
        }

        void advance_state(PoseFrame& frame, const u32 state, const f32 dt, const f32 weight) const {
            if (m_states[state])
                m_states[state]->advance(frame, {.dt = dt, .weight = weight});
            auto& live = frame.live[GraphPlayer::path_of(m_path, state)];
            live.weight += weight;
            live.phase = m_states[state] ? m_states[state]->phase(frame) : 0.0f;
        }

        void write_state(const PoseFrame& frame, const u32 state, PoseSample& out) const {
            if (m_states[state])
                m_states[state]->write(frame, out);
            else {
                rest(frame.rig, out);
                out.presence = 0.0f;
            }
        }

        [[nodiscard]] static bool passes(const PoseFrame& frame, const Test& test) {
            if (test.parameter < 0)
                return false;
            const auto& value = frame.values[static_cast<std::size_t>(test.parameter)];
            const bool is_on = value.kind == GraphParameter::Kind::Trigger ? value.trigger_left > 0.0f : value.is_on;
            switch (test.kind) {
                case GraphCondition::Test::Above:
                    return value.shown_number > test.value;
                case GraphCondition::Test::Below:
                    return value.shown_number < test.value;
                case GraphCondition::Test::On:
                    return is_on;
                case GraphCondition::Test::Off:
                    return !is_on;
            }
            return false;
        }

        [[nodiscard]] const Way* open_way(const PoseFrame& frame) const {
            for (const auto& way : m_ways) {
                if (way.to == m_current ||
                    (way.from != GraphTransition::ANYWHERE && way.from != static_cast<i32>(m_current)))
                    continue;
                if (way.tests.empty() && !way.waits_for_the_end)
                    continue;
                if (way.waits_for_the_end && seconds_left(frame) > way.seconds)
                    continue;
                if (std::ranges::all_of(way.tests, [&frame](const Test& test) { return passes(frame, test); }))
                    return &way;
            }
            return nullptr;
        }

        void go(PoseFrame& frame, const Way& way) {
            for (const auto& test : way.tests)
                if (test.kind == GraphCondition::Test::On)
                    frame.values[static_cast<std::size_t>(test.parameter)].trigger_left = 0.0f;

            const bool is_fading = m_previous.has_value() || m_is_frozen;
            const f32 phase = way.in_step && current() ? current()->phase(frame) : 0.0f;
            if (is_fading) {
                m_frozen = m_last;
                m_is_frozen = !m_frozen.joints.empty();
                m_previous.reset();
            } else {
                m_previous = m_current;
            }
            m_fade = way.seconds;
            m_blend = 0.0f;
            enter(frame, way.to, phase);
        }

        std::vector<std::unique_ptr<PoseNode>> m_states;
        std::vector<std::string> m_names;
        std::vector<Way> m_ways;
        u32 m_start;
        u32 m_current;
        std::optional<u32> m_previous;
        f32 m_fade{0.0f};
        f32 m_blend{1.0f};
        bool m_is_frozen{false};
        PoseSample m_frozen;
        mutable PoseSample m_last;
    };

    std::unique_ptr<PoseNode> make_machine(const u64 path, const resources::MachineNode& node,
                                           std::vector<std::unique_ptr<PoseNode>> states, const PoseNodeMaker& maker) {
        return std::make_unique<MachinePlay>(path, node, std::move(states), maker);
    }
} // namespace star::animation
