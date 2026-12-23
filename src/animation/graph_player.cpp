#include "star/animation/graph_player.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

#include "pose_nodes.hpp"

namespace star::animation {
    using resources::GraphParameter;

    constexpr f32 TRIGGER_LASTS = 0.2f;

    void ClipShelf::borrow(const resources::Rig& from, const resources::Rig& rig) {
        for (const auto& clip : from.clips) {
            auto fitted = std::make_unique<resources::Clip>(clip);
            std::erase_if(fitted->tracks, [&](resources::JointTrack& track) {
                const auto joint = rig.joint(from.joints[track.joint].name);
                track.joint = joint.value_or(0);
                return !joint;
            });
            std::erase_if(fitted->morph_tracks, [&](resources::MorphTrack& track) {
                const auto morph = rig.morph(from.morphs[track.morph].name);
                track.morph = morph.value_or(0);
                return !morph;
            });
            clips.push_back(fitted.get());
            borrowed.push_back(std::move(fitted));
        }
    }

    const resources::Clip* ClipShelf::find(const std::string_view name) const {
        const auto it = std::ranges::find_if(clips, [name](const auto* clip) { return clip->name == name; });
        return it != clips.end() ? *it : nullptr;
    }

    u64 GraphPlayer::path_of(const u64 parent, const u32 id) {
        return (parent ^ id) * 0x100000001b3ull + 0x9e3779b97f4a7c15ull;
    }

    GraphPlayer::GraphPlayer(const resources::AnimationGraph& graph, const resources::Rig& rig,
                             std::shared_ptr<const ClipShelf> clips)
        : m_clips(std::move(clips)) {
        for (const auto& parameter : graph.parameters) {
            m_names.push_back(parameter.name);
            m_values.push_back({.kind = parameter.kind,
                                .number = parameter.number,
                                .shown_number = parameter.number,
                                .smoothing = parameter.smoothing,
                                .is_on = parameter.is_on,
                                .point = parameter.point,
                                .shown_point = parameter.point});
        }
        PoseNodeMaker maker{graph, rig, *m_clips, m_nodes};
        m_root = maker.make(graph.graph, graph.graph.output, 0);
    }

    GraphPlayer::~GraphPlayer() = default;

    void GraphPlayer::carry_on_from(const GraphPlayer& before) {
        for (std::size_t i = 0; i < before.m_names.size(); ++i)
            if (auto* value = parameter(before.m_names[i]); value && value->kind == before.m_values[i].kind) {
                const f32 smoothing = value->smoothing;
                *value = before.m_values[i];
                value->smoothing = smoothing;
            }
        for (const auto& [path, node] : m_nodes)
            if (const auto it = before.m_nodes.find(path); it != before.m_nodes.end())
                node->take_over(*it->second);
        m_has_started = before.m_has_started;
    }

    ParameterValue* GraphPlayer::parameter(const std::string_view name) {
        const auto it = std::ranges::find(m_names, name);
        return it != m_names.end() ? &m_values[static_cast<std::size_t>(it - m_names.begin())] : nullptr;
    }

    ParameterValue* GraphPlayer::parameter(const std::string_view name, const GraphParameter::Kind kind) {
        auto* value = parameter(name);
        return value && value->kind == kind ? value : nullptr;
    }

    void ParameterValue::fire() {
        trigger_left = TRIGGER_LASTS;
    }

    void GraphPlayer::update(const resources::Rig& rig, const Matrix4& place, const f32 delta_time) {
        for (auto& value : m_values) {
            const f32 share = value.smoothing > 0.0f ? 1.0f - std::exp(-3.0f * delta_time / value.smoothing) : 1.0f;
            value.shown_number += (value.number - value.shown_number) * share;
            value.shown_point += (value.point - value.shown_point) * share;
        }

        m_live.clear();
        PoseFrame frame{rig, m_values, place.inversed(), m_events, m_live};
        if (!m_root) {
            rest(rig, m_sample);
            return;
        }
        if (!std::exchange(m_has_started, true))
            m_root->start(frame, 0.0f);
        m_root->advance(frame, {.dt = delta_time});
        for (auto& value : m_values)
            value.trigger_left = std::max(value.trigger_left - delta_time, 0.0f);
        m_root->write(frame, m_sample);
    }

    std::string GraphPlayer::state() const {
        return m_root ? m_root->state() : std::string{};
    }

    std::vector<std::string> GraphPlayer::take_events() {
        return std::exchange(m_events, {});
    }

    LivePart GraphPlayer::live(const u64 path) const {
        const auto it = m_live.find(path);
        return it != m_live.end() ? it->second : LivePart{};
    }

    std::unique_ptr<PoseNode> PoseNodeMaker::make(const resources::PoseGraph& graph, const u32 id, const u64 path) {
        const auto* node = graph.find(id);
        if (!node || std::ranges::contains(m_visiting, id))
            return nullptr;

        const u64 own_path = GraphPlayer::path_of(path, id);
        m_visiting.push_back(id);
        std::vector<std::unique_ptr<PoseNode>> inputs;
        for (const u32 input : node->inputs)
            inputs.push_back(make(graph, input, path));
        m_visiting.pop_back();

        auto made = std::visit(
            [&]<typename T>(const T& body) {
                if constexpr (std::is_same_v<T, resources::ClipNode>)
                    return make_clip(own_path, body, *this);
                else if constexpr (std::is_same_v<T, resources::BlendNode>)
                    return make_blend(own_path, body, std::move(inputs), *this);
                else if constexpr (std::is_same_v<T, resources::PlaneBlendNode>)
                    return make_plane_blend(own_path, body, std::move(inputs), *this);
                else if constexpr (std::is_same_v<T, resources::LayerNode>)
                    return make_layer(own_path, body, std::move(inputs), *this);
                else if constexpr (std::is_same_v<T, resources::LookNode>)
                    return make_look(own_path, body, std::move(inputs), *this);
                else if constexpr (std::is_same_v<T, resources::ReachNode>)
                    return make_reach(own_path, body, std::move(inputs), *this);
                else {
                    const auto visiting = std::exchange(m_visiting, {});
                    std::vector<std::unique_ptr<PoseNode>> states;
                    for (u32 i = 0; i < body.states.size(); ++i)
                        states.push_back(
                            make(body.states[i].graph, body.states[i].graph.output, GraphPlayer::path_of(own_path, i)));
                    m_visiting = visiting;
                    return make_machine(own_path, body, std::move(states), *this);
                }
            },
            node->body);
        if (made)
            m_made[own_path] = made.get();
        return made;
    }

    i32 PoseNodeMaker::parameter(const std::string& name) const {
        const auto it = std::ranges::find(m_graph.parameters, name, &GraphParameter::name);
        return it != m_graph.parameters.end() ? static_cast<i32>(it - m_graph.parameters.begin()) : -1;
    }

    i32 PoseNodeMaker::joint(const std::string& name) const {
        const auto joint = m_rig.joint(name);
        return joint ? static_cast<i32>(*joint) : -1;
    }

    std::vector<std::pair<f32, std::string>> PoseNodeMaker::events_of(const std::string& clip) const {
        std::vector<std::pair<f32, std::string>> events;
        for (const auto& event : m_graph.events)
            if (event.clip == clip)
                events.emplace_back(event.time, event.name);
        return events;
    }

    f32 PoseFrame::number(const i32 parameter, const f32 otherwise) const {
        if (parameter < 0)
            return otherwise;
        const auto& value = values[static_cast<std::size_t>(parameter)];
        return value.kind == GraphParameter::Kind::Switch ? (value.is_on ? 1.0f : 0.0f) : value.shown_number;
    }

    void rest(const resources::Rig& rig, PoseSample& out) {
        out.joints.resize(rig.joints.size());
        for (std::size_t i = 0; i < rig.joints.size(); ++i)
            out.joints[i] = rig.joints[i].rest;
        out.morphs = rig.rest_morphs();
        out.travel = {};
        out.presence = 1.0f;
    }

    void blend_into(PoseSample& out, const PoseSample& other, const f32 amount) {
        for (std::size_t i = 0; i < out.joints.size(); ++i)
            out.joints[i] = resources::blend(out.joints[i], other.joints[i], amount);
        for (std::size_t i = 0; i < out.morphs.size(); ++i)
            out.morphs[i] += (other.morphs[i] - out.morphs[i]) * amount;
        out.travel += (other.travel - out.travel) * amount;
        out.presence += (other.presence - out.presence) * amount;
    }
} // namespace star::animation
