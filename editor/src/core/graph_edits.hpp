#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "star/resources/animation/animation_graph.hpp"

namespace star::editor {
    using GraphPath = std::vector<u32>;

    [[nodiscard]] resources::PoseGraph* poses_at(resources::AnimationGraph& graph, const GraphPath& path);
    [[nodiscard]] resources::MachineNode* machine_at(resources::AnimationGraph& graph, const GraphPath& path);

    [[nodiscard]] std::string title_of(const resources::GraphNode& node);
    [[nodiscard]] std::string kind_title(const resources::GraphNodeBody& body);
    [[nodiscard]] std::string free_name(std::string_view wanted, const std::vector<std::string>& taken);

    u32 add_node(resources::PoseGraph& graph, resources::GraphNodeBody body, const Vector2& place);
    void remove_nodes(resources::PoseGraph& graph, const std::vector<u32>& ids);
    [[nodiscard]] std::vector<u32> duplicate_nodes(resources::PoseGraph& graph, const std::vector<u32>& ids,
                                                   const Vector2& offset);
    bool connect(resources::PoseGraph& graph, u32 from, u32 to, std::size_t pin);
    void disconnect(resources::PoseGraph& graph, u32 from);
    [[nodiscard]] std::optional<std::pair<u32, std::size_t>> use_of(const resources::PoseGraph& graph, u32 from);
    void remove_pin(resources::GraphNode& node, std::size_t pin);

    u32 add_state(resources::MachineNode& machine, std::string_view name, const Vector2& place,
                  resources::PoseGraph graph = {});
    void remove_states(resources::MachineNode& machine, const std::vector<u32>& states);
    [[nodiscard]] std::vector<u32> duplicate_states(resources::MachineNode& machine, const std::vector<u32>& states,
                                                    const Vector2& offset);
    std::size_t add_transition(resources::MachineNode& machine, i32 from, u32 to);

    void rename_parameter(resources::AnimationGraph& graph, const std::string& from, const std::string& to);
    [[nodiscard]] resources::PoseGraph graph_with_clip(const std::string& clip);
} // namespace star::editor
