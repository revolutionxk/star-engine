#include "star/resources/animation/animation_graph.hpp"

#include <algorithm>
#include <utility>

#include <spdlog/fmt/fmt.h>

#include "star/core/reflection/json.hpp"
#include "star/math/json.hpp"

namespace star::resources {
    constexpr const char* ROOT = "star_animation_graph";

    using Problems = std::vector<std::string>;

    static nlohmann::json write_graph(const PoseGraph& graph);
    static PoseGraph read_graph(const nlohmann::json& j, Problems& problems);

    template<typename T>
    static T read_fields(const nlohmann::json& j, Problems& problems) {
        T value;
        reflection::read_json(j, value, [&](std::string problem) {
            problems.push_back(std::string{reflection::type_name<T>()} + ": " + std::move(problem));
        });
        return value;
    }

    template<typename T>
    static nlohmann::json write_all(const std::vector<T>& values) {
        auto list = nlohmann::json::array();
        for (const auto& value : values)
            list.push_back(reflection::write_json(value));
        return list;
    }

    template<typename T>
    static std::vector<T> read_all(const nlohmann::json& j, const char* key, Problems& problems) {
        std::vector<T> values;
        for (const auto& item : j.value(key, nlohmann::json::array()))
            values.push_back(read_fields<T>(item, problems));
        return values;
    }

    const GraphNode* PoseGraph::find(const u32 id) const {
        const auto it = std::ranges::find(nodes, id, &GraphNode::id);
        return id != 0 && it != nodes.end() ? &*it : nullptr;
    }

    GraphNode* PoseGraph::find(const u32 id) {
        return const_cast<GraphNode*>(std::as_const(*this).find(id));
    }

    u32 PoseGraph::free_id() const {
        u32 id = 0;
        for (const auto& node : nodes)
            id = std::max(id, node.id);
        return id + 1;
    }

    std::size_t GraphNode::input_count() const {
        if (const auto* blend = std::get_if<BlendNode>(&body))
            return blend->points.size();
        if (const auto* blend = std::get_if<PlaneBlendNode>(&body))
            return blend->points.size();
        if (std::holds_alternative<LayerNode>(body))
            return 2;
        return std::holds_alternative<LookNode>(body) || std::holds_alternative<ReachNode>(body) ? 1 : 0;
    }

    std::string GraphNode::input_name(const std::size_t index) const {
        if (const auto* blend = std::get_if<BlendNode>(&body))
            return fmt::format("{:g}", blend->points[index]);
        if (const auto* blend = std::get_if<PlaneBlendNode>(&body))
            return fmt::format("{:g}, {:g}", blend->points[index].x, blend->points[index].y);
        if (std::holds_alternative<LayerNode>(body))
            return index == 0 ? "Body" : "Layer";
        return "Pose";
    }

    void GraphNode::fit_inputs() {
        inputs.resize(input_count(), 0);
    }

    const GraphParameter* AnimationGraph::parameter(const std::string_view name) const {
        const auto it = std::ranges::find(parameters, name, &GraphParameter::name);
        return it != parameters.end() ? &*it : nullptr;
    }

    std::string_view kind_name(const GraphNodeBody& body) {
        return std::visit([]<typename T>(const T&) { return reflection::type_name<T>(); }, body);
    }

    template<std::size_t... I>
    static std::vector<GraphNodeBody> every_kind(std::index_sequence<I...>) {
        return {std::variant_alternative_t<I, GraphNodeBody>{}...};
    }

    std::vector<GraphNodeBody> every_node_kind() {
        return every_kind(std::make_index_sequence<std::variant_size_v<GraphNodeBody>>{});
    }

    static nlohmann::json write_machine(const MachineNode& machine) {
        auto states = nlohmann::json::array();
        for (const auto& state : machine.states)
            states.push_back({{"name", state.name}, {"place", state.place}, {"graph", write_graph(state.graph)}});
        auto transitions = nlohmann::json::array();
        for (const auto& transition : machine.transitions) {
            auto j = reflection::write_json(transition);
            j["conditions"] = write_all(transition.conditions);
            transitions.push_back(std::move(j));
        }
        return {{"states", std::move(states)},
                {"transitions", std::move(transitions)},
                {"start", machine.start},
                {"anywhere_place", machine.anywhere_place}};
    }

    static MachineNode read_machine(const nlohmann::json& j, Problems& problems) {
        MachineNode machine{.start = j.value("start", 0u),
                            .anywhere_place = j.value("anywhere_place", MachineNode{}.anywhere_place)};
        for (const auto& state : j.value("states", nlohmann::json::array()))
            machine.states.push_back({.name = state.value("name", std::string{}),
                                      .place = state.value("place", Vector2{}),
                                      .graph = read_graph(state.value("graph", nlohmann::json::object()), problems)});
        const auto count = static_cast<i32>(machine.states.size());
        for (const auto& item : j.value("transitions", nlohmann::json::array())) {
            auto transition = read_fields<GraphTransition>(item, problems);
            transition.conditions = read_all<GraphCondition>(item, "conditions", problems);
            if (transition.to >= 0 && transition.to < count && transition.from >= GraphTransition::ANYWHERE &&
                transition.from < count)
                machine.transitions.push_back(std::move(transition));
            else
                problems.push_back("a transition leads to a state that does not exist");
        }
        if (machine.start >= machine.states.size())
            machine.start = 0;
        return machine;
    }

    static nlohmann::json write_node(const GraphNode& node) {
        auto j = std::visit(
            []<typename T>(const T& body) {
                if constexpr (std::is_same_v<T, MachineNode>)
                    return write_machine(body);
                else
                    return reflection::write_json(body);
            },
            node.body);
        j["kind"] = kind_name(node.body);
        j["id"] = node.id;
        j["title"] = node.name;
        j["place"] = node.place;
        j["inputs"] = node.inputs;
        return j;
    }

    static bool read_node(const nlohmann::json& j, GraphNode& node, Problems& problems) {
        const auto kind = j.value("kind", std::string{});
        const auto kinds = every_node_kind();
        const auto it = std::ranges::find(kinds, kind, [](const GraphNodeBody& body) { return kind_name(body); });
        if (it == kinds.end()) {
            problems.push_back("there is no node of the kind '" + kind + "'");
            return false;
        }
        node = {.id = j.value("id", 0u),
                .name = j.value("title", std::string{}),
                .place = j.value("place", Vector2{}),
                .inputs = j.value("inputs", std::vector<u32>{}),
                .body = *it};
        std::visit(
            [&]<typename T>(T& body) {
                if constexpr (std::is_same_v<T, MachineNode>)
                    body = read_machine(j, problems);
                else
                    body = read_fields<T>(j, problems);
            },
            node.body);
        node.fit_inputs();
        return true;
    }

    static nlohmann::json write_graph(const PoseGraph& graph) {
        auto nodes = nlohmann::json::array();
        for (const auto& node : graph.nodes)
            nodes.push_back(write_node(node));
        return {{"nodes", std::move(nodes)}, {"output", graph.output}, {"output_place", graph.output_place}};
    }

    static PoseGraph read_graph(const nlohmann::json& j, Problems& problems) {
        PoseGraph graph{.output = j.value("output", 0u),
                        .output_place = j.value("output_place", PoseGraph{}.output_place)};
        for (const auto& item : j.value("nodes", nlohmann::json::array()))
            if (GraphNode node; read_node(item, node, problems))
                graph.nodes.push_back(std::move(node));
        return graph;
    }

    nlohmann::json graph_to_json(const AnimationGraph& graph) {
        return {{ROOT,
                 {{"model", graph.model},
                  {"more_clips", graph.more_clips},
                  {"parameters", write_all(graph.parameters)},
                  {"events", write_all(graph.events)},
                  {"graph", write_graph(graph.graph)}}}};
    }

    AnimationGraph graph_from_json(const nlohmann::json& document, Problems& problems) {
        const auto& j = document.at(ROOT);
        return {.model = j.value("model", AssetId{}),
                .more_clips = j.value("more_clips", std::vector<AssetId>{}),
                .parameters = read_all<GraphParameter>(j, "parameters", problems),
                .events = read_all<ClipEvent>(j, "events", problems),
                .graph = read_graph(j.value("graph", nlohmann::json::object()), problems)};
    }
} // namespace star::resources
