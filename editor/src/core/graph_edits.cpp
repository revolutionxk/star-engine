#include "graph_edits.hpp"

#include <algorithm>
#include <map>
#include <utility>

#include <spdlog/fmt/fmt.h>

namespace star::editor {
    using resources::GraphNode;
    using resources::GraphTransition;
    using resources::MachineNode;
    using resources::PoseGraph;

    static MachineNode* machine_in(PoseGraph* graph, const u32 id) {
        auto* node = graph ? graph->find(id) : nullptr;
        return node ? std::get_if<MachineNode>(&node->body) : nullptr;
    }

    static PoseGraph* walk(resources::AnimationGraph& graph, const GraphPath& path) {
        auto* poses = &graph.graph;
        for (std::size_t step = 0; step + 1 < path.size(); step += 2) {
            auto* machine = machine_in(poses, path[step]);
            if (!machine || path[step + 1] >= machine->states.size())
                return nullptr;
            poses = &machine->states[path[step + 1]].graph;
        }
        return poses;
    }

    PoseGraph* poses_at(resources::AnimationGraph& graph, const GraphPath& path) {
        return path.size() % 2 == 0 ? walk(graph, path) : nullptr;
    }

    MachineNode* machine_at(resources::AnimationGraph& graph, const GraphPath& path) {
        return path.size() % 2 == 1 ? machine_in(walk(graph, path), path.back()) : nullptr;
    }

    std::string title_of(const GraphNode& node) {
        if (!node.name.empty())
            return node.name;
        return std::visit(
            []<typename T>(const T& body) -> std::string {
                if constexpr (std::is_same_v<T, resources::ClipNode>)
                    return body.clip.empty() ? "Clip" : body.clip;
                else if constexpr (std::is_same_v<T, resources::BlendNode>)
                    return body.parameter.empty() ? "Blend" : "Blend by " + body.parameter;
                else if constexpr (std::is_same_v<T, resources::PlaneBlendNode>)
                    return "Blend 2D";
                else if constexpr (std::is_same_v<T, MachineNode>)
                    return "States";
                else if constexpr (std::is_same_v<T, resources::LayerNode>)
                    return body.joint.empty() ? "Layer" : "Layer on " + body.joint;
                else if constexpr (std::is_same_v<T, resources::LookNode>)
                    return body.target.empty() ? "Look at" : "Look at " + body.target;
                else
                    return body.target.empty() ? "Reach" : "Reach " + body.target;
            },
            node.body);
    }

    std::string kind_title(const resources::GraphNodeBody& body) {
        return title_of({.body = resources::every_node_kind()[body.index()]});
    }

    std::string free_name(const std::string_view wanted, const std::vector<std::string>& taken) {
        std::string name{wanted};
        for (int i = 2; std::ranges::contains(taken, name); ++i)
            name = fmt::format("{} {}", wanted, i);
        return name;
    }

    u32 add_node(PoseGraph& graph, resources::GraphNodeBody body, const Vector2& place) {
        GraphNode node{.id = graph.free_id(), .place = place, .body = std::move(body)};
        node.fit_inputs();
        if (graph.nodes.empty())
            graph.output = node.id;
        graph.nodes.push_back(std::move(node));
        return graph.nodes.back().id;
    }

    void disconnect(PoseGraph& graph, const u32 from) {
        if (graph.output == from)
            graph.output = 0;
        for (auto& node : graph.nodes)
            std::ranges::replace(node.inputs, from, 0u);
    }

    void remove_nodes(PoseGraph& graph, const std::vector<u32>& ids) {
        for (const u32 id : ids)
            disconnect(graph, id);
        std::erase_if(graph.nodes, [&ids](const GraphNode& node) { return std::ranges::contains(ids, node.id); });
    }

    std::vector<u32> duplicate_nodes(PoseGraph& graph, const std::vector<u32>& ids, const Vector2& offset) {
        std::map<u32, u32> copies;
        for (const u32 id : ids)
            if (const auto* node = graph.find(id)) {
                auto copy = *node;
                copy.id = copies[id] = graph.free_id();
                copy.place += offset;
                graph.nodes.push_back(std::move(copy));
            }
        std::vector<u32> made;
        for (const auto& [id, copy] : copies) {
            made.push_back(copy);
            for (u32& input : graph.find(copy)->inputs) {
                const auto it = copies.find(input);
                input = it != copies.end() ? it->second : 0;
            }
        }
        return made;
    }

    static bool leads_to(const PoseGraph& graph, const u32 from, const u32 to) {
        const auto* node = graph.find(from);
        return node && (from == to ||
                        std::ranges::any_of(node->inputs, [&](const u32 input) { return leads_to(graph, input, to); }));
    }

    bool connect(PoseGraph& graph, const u32 from, const u32 to, const std::size_t pin) {
        auto* node = graph.find(to);
        if (!graph.find(from) || (to != 0 && (!node || pin >= node->inputs.size() || leads_to(graph, from, to))))
            return false;
        disconnect(graph, from);
        (node ? node->inputs[pin] : graph.output) = from;
        return true;
    }

    std::optional<std::pair<u32, std::size_t>> use_of(const PoseGraph& graph, const u32 from) {
        if (graph.output == from)
            return std::pair{0u, std::size_t{0}};
        for (const auto& node : graph.nodes)
            if (const auto it = std::ranges::find(node.inputs, from); it != node.inputs.end())
                return std::pair{node.id, static_cast<std::size_t>(it - node.inputs.begin())};
        return std::nullopt;
    }

    void remove_pin(GraphNode& node, const std::size_t pin) {
        const auto erase = [pin](auto& points) {
            if (pin < points.size())
                points.erase(points.begin() + static_cast<std::ptrdiff_t>(pin));
        };
        if (auto* blend = std::get_if<resources::BlendNode>(&node.body))
            erase(blend->points);
        else if (auto* plane = std::get_if<resources::PlaneBlendNode>(&node.body))
            erase(plane->points);
        erase(node.inputs);
    }

    static std::string free_state_name(const MachineNode& machine, const std::string_view wanted) {
        std::vector<std::string> taken;
        for (const auto& state : machine.states)
            taken.push_back(state.name);
        return free_name(wanted, taken);
    }

    u32 add_state(MachineNode& machine, const std::string_view name, const Vector2& place, PoseGraph graph) {
        machine.states.push_back({.name = free_state_name(machine, name), .place = place, .graph = std::move(graph)});
        return static_cast<u32>(machine.states.size() - 1);
    }

    void remove_states(MachineNode& machine, const std::vector<u32>& states) {
        constexpr i32 GONE = -2;
        std::vector<i32> now;
        std::vector<resources::GraphState> kept;
        for (u32 i = 0; i < machine.states.size(); ++i) {
            const bool is_gone = std::ranges::contains(states, i);
            now.push_back(is_gone ? GONE : static_cast<i32>(kept.size()));
            if (!is_gone)
                kept.push_back(std::move(machine.states[i]));
        }
        machine.states = std::move(kept);
        for (auto& transition : machine.transitions) {
            transition.to = now[static_cast<std::size_t>(transition.to)];
            if (transition.from != GraphTransition::ANYWHERE)
                transition.from = now[static_cast<std::size_t>(transition.from)];
        }
        std::erase_if(machine.transitions,
                      [](const GraphTransition& way) { return way.from == GONE || way.to == GONE; });
        const i32 start = machine.start < now.size() ? now[machine.start] : GONE;
        machine.start = start == GONE ? 0 : static_cast<u32>(start);
    }

    std::vector<u32> duplicate_states(MachineNode& machine, const std::vector<u32>& states, const Vector2& offset) {
        std::vector<u32> made;
        for (const u32 state : states)
            if (state < machine.states.size()) {
                const auto copy = machine.states[state];
                made.push_back(add_state(machine, copy.name, copy.place + offset, copy.graph));
            }
        return made;
    }

    std::size_t add_transition(MachineNode& machine, const i32 from, const u32 to) {
        machine.transitions.push_back({.from = from, .to = static_cast<i32>(to)});
        return machine.transitions.size() - 1;
    }

    static void rename_in(PoseGraph& graph, const std::string& from, const std::string& to) {
        const auto change = [&](std::string& name) {
            if (name == from)
                name = to;
        };
        for (auto& node : graph.nodes)
            std::visit(
                [&]<typename T>(T& body) {
                    if constexpr (requires { body.speed_by; })
                        change(body.speed_by);
                    if constexpr (requires { body.weight_by; })
                        change(body.weight_by);
                    if constexpr (requires { body.parameter; })
                        change(body.parameter);
                    if constexpr (requires { body.target; })
                        change(body.target);
                    if constexpr (std::is_same_v<T, resources::PlaneBlendNode>) {
                        change(body.x);
                        change(body.y);
                    }
                    if constexpr (std::is_same_v<T, MachineNode>) {
                        for (auto& state : body.states)
                            rename_in(state.graph, from, to);
                        for (auto& transition : body.transitions)
                            for (auto& condition : transition.conditions)
                                change(condition.parameter);
                    }
                },
                node.body);
    }

    void rename_parameter(resources::AnimationGraph& graph, const std::string& from, const std::string& to) {
        for (auto& parameter : graph.parameters)
            if (parameter.name == from)
                parameter.name = to;
        rename_in(graph.graph, from, to);
    }

    PoseGraph graph_with_clip(const std::string& clip) {
        PoseGraph graph{.output_place = {260.0f, 0.0f}};
        add_node(graph, resources::ClipNode{.clip = clip}, {});
        return graph;
    }
} // namespace star::editor
