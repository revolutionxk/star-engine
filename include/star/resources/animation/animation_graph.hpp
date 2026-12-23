#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::resources {
    struct GraphParameter {
        enum class Kind : u8 {
            Number,
            Switch,
            Trigger,
            Point,
        };

        std::string name;
        Kind kind{Kind::Number};
        f32 number{0.0f};
        f32 smallest{0.0f};
        f32 largest{1.0f};
        f32 smoothing{0.0f};
        bool is_on{false};
        Vector3 point;
    };

    struct GraphNode;

    struct PoseGraph {
        std::vector<GraphNode> nodes;
        u32 output{0};
        Vector2 output_place{420.0f, 0.0f};

        [[nodiscard]] const GraphNode* find(u32 id) const;
        [[nodiscard]] GraphNode* find(u32 id);
        [[nodiscard]] u32 free_id() const;
    };

    struct ClipNode {
        std::string clip;
        f32 speed{1.0f};
        std::string speed_by;
        bool loops{true};
        bool moves_the_root{false};
    };

    struct BlendNode {
        std::string parameter;
        bool in_step{true};
        std::vector<f32> points{0.0f, 1.0f};
    };

    struct PlaneBlendNode {
        std::string x;
        std::string y;
        bool in_step{true};
        std::vector<Vector2> points{{0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.0f}};
    };

    struct LayerNode {
        std::string joint;
        f32 softness{0.0f};
        f32 weight{1.0f};
        std::string weight_by;
        bool adds{false};
    };

    struct LookNode {
        std::string joint;
        std::string target;
        Vector3 forward{0.0f, 0.0f, 1.0f};
        f32 joints{1.0f};
        f32 most{70.0f};
        f32 weight{1.0f};
        std::string weight_by;
    };

    struct ReachNode {
        std::string joint;
        std::string target;
        f32 weight{1.0f};
        std::string weight_by;
    };

    struct GraphCondition {
        enum class Test : u8 {
            Above,
            Below,
            On,
            Off,
        };

        std::string parameter;
        Test test{Test::Above};
        f32 value{0.0f};
    };

    struct GraphTransition {
        static constexpr i32 ANYWHERE = -1;

        i32 from{ANYWHERE};
        i32 to{0};
        f32 seconds{0.2f};
        bool waits_for_the_end{false};
        bool in_step{false};
        std::vector<GraphCondition> conditions;
    };

    struct GraphState {
        std::string name;
        Vector2 place;
        PoseGraph graph;
    };

    struct MachineNode {
        std::vector<GraphState> states;
        std::vector<GraphTransition> transitions;
        u32 start{0};
        Vector2 anywhere_place{0.0f, -160.0f};
    };

    using GraphNodeBody =
        std::variant<ClipNode, BlendNode, PlaneBlendNode, MachineNode, LayerNode, LookNode, ReachNode>;

    struct GraphNode {
        u32 id{0};
        std::string name;
        Vector2 place;
        std::vector<u32> inputs;
        GraphNodeBody body;

        [[nodiscard]] std::size_t input_count() const;
        [[nodiscard]] std::string input_name(std::size_t index) const;
        void fit_inputs();
    };

    struct ClipEvent {
        std::string clip;
        std::string name;
        f32 time{0.0f};
    };

    struct AnimationGraph {
        AssetId model;
        std::vector<AssetId> more_clips;
        std::vector<GraphParameter> parameters;
        std::vector<ClipEvent> events;
        PoseGraph graph;
        u32 revision{0};

        [[nodiscard]] const GraphParameter* parameter(std::string_view name) const;
    };

    [[nodiscard]] std::string_view kind_name(const GraphNodeBody& body);
    [[nodiscard]] std::vector<GraphNodeBody> every_node_kind();

    [[nodiscard]] nlohmann::json graph_to_json(const AnimationGraph& graph);
    [[nodiscard]] AnimationGraph graph_from_json(const nlohmann::json& document, std::vector<std::string>& problems);
} // namespace star::resources

namespace star {
    template<>
    struct reflection::TypeInfo<resources::GraphParameter> {
        using Parameter = resources::GraphParameter;
        static constexpr std::string_view name = "GraphParameter";
        static constexpr auto fields = std::make_tuple(
            field("name", "Name", &Parameter::name),
            field("kind", "Kind", &Parameter::kind) | attr::EnumOptions("Number", "Switch", "Trigger", "Point"),
            field("number", "Value", &Parameter::number), field("smallest", "Smallest", &Parameter::smallest),
            field("largest", "Largest", &Parameter::largest),
            field("smoothing", "Smoothing", &Parameter::smoothing) | attr::Range{0.0f, 10.0f} | attr::Speed{0.01f} |
                attr::Tooltip{"Seconds it takes to follow a new value"},
            field("on", "On", &Parameter::is_on), field("point", "Point", &Parameter::point));
    };

    template<>
    struct reflection::TypeInfo<resources::ClipNode> {
        using Node = resources::ClipNode;
        static constexpr std::string_view name = "Clip";
        static constexpr auto fields = std::make_tuple(
            field("clip", "Clip", &Node::clip),
            field("speed", "Speed", &Node::speed) | attr::Range{-10.0f, 10.0f} | attr::Speed{0.01f},
            field("speed_by", "Speed from", &Node::speed_by) |
                attr::Tooltip{"A number that multiplies the speed while it plays"},
            field("loops", "Loop", &Node::loops),
            field("moves_the_root", "Root motion", &Node::moves_the_root) |
                attr::Tooltip{"Takes the steps out of the animation and gives them to the script as Travel"});
    };

    template<>
    struct reflection::TypeInfo<resources::BlendNode> {
        using Node = resources::BlendNode;
        static constexpr std::string_view name = "Blend";
        static constexpr auto fields = std::make_tuple(
            field("parameter", "Follows", &Node::parameter) |
                attr::Tooltip{"The number that chooses between the poses"},
            field("in_step", "In step", &Node::in_step) |
                attr::Tooltip{"The clips stay at the same part of their cycle, so the feet land together"},
            field("points", "Points", &Node::points) | attr::HideInEditor{});
    };

    template<>
    struct reflection::TypeInfo<resources::PlaneBlendNode> {
        using Node = resources::PlaneBlendNode;
        static constexpr std::string_view name = "Blend2D";
        static constexpr auto fields = std::make_tuple(
            field("x", "X follows", &Node::x), field("y", "Y follows", &Node::y),
            field("in_step", "In step", &Node::in_step) |
                attr::Tooltip{"The clips stay at the same part of their cycle, so the feet land together"},
            field("points", "Points", &Node::points) | attr::HideInEditor{});
    };

    template<>
    struct reflection::TypeInfo<resources::LayerNode> {
        using Node = resources::LayerNode;
        static constexpr std::string_view name = "Layer";
        static constexpr auto fields = std::make_tuple(
            field("joint", "From joint", &Node::joint) |
                attr::Tooltip{"The layer covers this joint and everything below it. Empty covers the whole body"},
            field("softness", "Softness", &Node::softness) | attr::Range{0.0f, 10.0f} | attr::Speed{0.05f} |
                attr::Tooltip{"Over how many joints the layer comes in"},
            field("weight", "Weight", &Node::weight) | attr::Range{0.0f, 1.0f} | attr::Speed{0.01f},
            field("weight_by", "Weight from", &Node::weight_by),
            field("adds", "Add", &Node::adds) |
                attr::Tooltip{"Adds what moves away from the rest pose, instead of replacing the body"});
    };

    template<>
    struct reflection::TypeInfo<resources::LookNode> {
        using Node = resources::LookNode;
        static constexpr std::string_view name = "LookAt";
        static constexpr auto fields = std::make_tuple(
            field("joint", "Joint", &Node::joint) | attr::Tooltip{"The one that turns, such as the head"},
            field("target", "Target", &Node::target) | attr::Tooltip{"A point in the world"},
            field("forward", "Forward", &Node::forward) | attr::Speed{0.01f} |
                attr::Tooltip{"Where the model faces when it rests"},
            field("joints", "Joints", &Node::joints) | attr::Range{1.0f, 8.0f} | attr::Speed{1.0f} |
                attr::Tooltip{"How many joints share the turn, counting up from this one"},
            field("most", "Most", &Node::most) | attr::Range{0.0f, 180.0f} | attr::Speed{0.5f} |
                attr::Tooltip{"In degrees"},
            field("weight", "Weight", &Node::weight) | attr::Range{0.0f, 1.0f} | attr::Speed{0.01f},
            field("weight_by", "Weight from", &Node::weight_by));
    };

    template<>
    struct reflection::TypeInfo<resources::ReachNode> {
        using Node = resources::ReachNode;
        static constexpr std::string_view name = "Reach";
        static constexpr auto fields =
            std::make_tuple(field("joint", "Joint", &Node::joint) |
                                attr::Tooltip{"The hand or foot. The two joints above it bend to get there"},
                            field("target", "Target", &Node::target) | attr::Tooltip{"A point in the world"},
                            field("weight", "Weight", &Node::weight) | attr::Range{0.0f, 1.0f} | attr::Speed{0.01f},
                            field("weight_by", "Weight from", &Node::weight_by));
    };

    template<>
    struct reflection::TypeInfo<resources::GraphCondition> {
        using Condition = resources::GraphCondition;
        static constexpr std::string_view name = "GraphCondition";
        static constexpr auto fields =
            std::make_tuple(field("parameter", "Parameter", &Condition::parameter),
                            field("test", "Is", &Condition::test) | attr::EnumOptions("Above", "Below", "On", "Off"),
                            field("value", "Value", &Condition::value) | attr::Speed{0.01f});
    };

    template<>
    struct reflection::TypeInfo<resources::GraphTransition> {
        using Transition = resources::GraphTransition;
        static constexpr std::string_view name = "GraphTransition";
        static constexpr auto fields =
            std::make_tuple(field("from", "From", &Transition::from) | attr::HideInEditor{},
                            field("to", "To", &Transition::to) | attr::HideInEditor{},
                            field("seconds", "Fade", &Transition::seconds) | attr::Range{0.0f, 10.0f} |
                                attr::Speed{0.01f} | attr::Tooltip{"Seconds it takes to get to the next state"},
                            field("waits_for_the_end", "Wait for the end", &Transition::waits_for_the_end) |
                                attr::Tooltip{"Leaves when the clip of the state is about to end"},
                            field("in_step", "In step", &Transition::in_step) |
                                attr::Tooltip{"The next state starts at the same part of its cycle"});
    };

    template<>
    struct reflection::TypeInfo<resources::ClipEvent> {
        using Event = resources::ClipEvent;
        static constexpr std::string_view name = "ClipEvent";
        static constexpr auto fields =
            std::make_tuple(field("clip", "Clip", &Event::clip), field("name", "Name", &Event::name),
                            field("time", "Time", &Event::time) | attr::Range{0.0f, 600.0f} | attr::Speed{0.01f} |
                                attr::Tooltip{"Seconds from the start of the clip"});
    };

    template<>
    struct reflection::TypeInfo<resources::MachineNode> {
        static constexpr std::string_view name = "States";
        static constexpr auto fields = std::make_tuple();
    };
} // namespace star
