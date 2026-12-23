#include "graph_details.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <utility>

#include "../core/visuals.hpp"
#include "star/animation/graph_player.hpp"
#include "star/resources/rig/rig.hpp"

namespace star::editor {
    using resources::AnimationGraph;
    using resources::GraphCondition;
    using resources::GraphParameter;
    using Kind = resources::GraphParameter::Kind;

    using Fields = std::vector<std::unique_ptr<Field>>;

    static const std::vector<std::string> KIND_NAMES{"Number", "Switch", "Trigger", "Point"};

    template<typename T>
    static T& or_spare(T* value) {
        static T spare;
        return value ? *value : spare = T{};
    }

    static void add_remover(Rml::Element& parent, const char* tip, std::function<void()> remove) {
        auto& button = ui::append(parent, "div", "tool");
        button.SetAttribute("tip", tip);
        ui::append(button, "svg").SetAttribute("src", "/icons/x.svg");
        ui::on(button, "click", [remove = std::move(remove)](Rml::Event&) { remove(); });
    }

    static std::string stem_of(const resources::AssetId& id) {
        return id.is_empty() ? std::string{}
                             : std::filesystem::path{id.name.substr(0, id.name.find('#'))}.stem().string();
    }

    GraphDetails::GraphDetails(GraphDocument& document, PropertyInstancer& instancer, Popups& popups,
                               ColorPicker& colors, Player player)
        : m_document(document), m_popups(popups), m_sheet(instancer, popups, colors),
          m_edit{.begin = [this] { m_document.begin(); }, .commit = [this] { m_document.commit(); }},
          m_player(std::move(player)) {
        auto& types = reflection::TypeRegistry::instance();
        types.register_type<resources::ClipNode>();
        types.register_type<resources::BlendNode>();
        types.register_type<resources::PlaneBlendNode>();
        types.register_type<resources::LayerNode>();
        types.register_type<resources::LookNode>();
        types.register_type<resources::ReachNode>();
        types.register_type<resources::GraphTransition>();
    }

    void GraphDetails::update(const GraphPath& path, GraphSelection& selection) {
        Shown now{m_document.structure(), path, selection, clip_in(path, selection)};
        if (m_shown == now) {
            m_sheet.refresh();
            return;
        }
        m_shown = std::move(now);
        m_sheet.clear();
        if (m_document.graph())
            build(selection);
        m_sheet.publish();
    }

    std::string GraphDetails::clip_in(const GraphPath& path, const GraphSelection& selection) const {
        auto* graph = m_document.graph();
        const auto* poses = graph && selection.items.size() == 1 ? poses_at(*graph, path) : nullptr;
        const auto* selected = poses ? poses->find(selection.items.front()) : nullptr;
        const auto* clip = selected ? std::get_if<resources::ClipNode>(&selected->body) : nullptr;
        return clip ? clip->clip : std::string{};
    }

    resources::GraphNode* GraphDetails::node(const u32 id) const {
        auto* graph = m_document.graph();
        auto* poses = graph && m_shown ? poses_at(*graph, m_shown->path) : nullptr;
        return poses ? poses->find(id) : nullptr;
    }

    resources::MachineNode* GraphDetails::machine() const {
        auto* graph = m_document.graph();
        return graph && m_shown ? machine_at(*graph, m_shown->path) : nullptr;
    }

    resources::GraphTransition* GraphDetails::transition(const std::size_t index) const {
        auto* now = machine();
        return now && index < now->transitions.size() ? &now->transitions[index] : nullptr;
    }

    f32 GraphDetails::phase_of(const u32 id) const {
        const auto* now = m_player();
        u64 path = 0;
        for (const u32 step : m_shown->path)
            path = animation::GraphPlayer::path_of(path, step);
        return now ? now->live(animation::GraphPlayer::path_of(path, id)).phase : 0.0f;
    }

    std::vector<std::string> GraphDetails::names_for(const std::string_view field) const {
        if (field == "clip")
            return m_document.clips();
        std::vector<std::string> names;
        if (field == "joint")
            names = m_document.joints();
        else if (field == "target")
            names = m_document.parameters({Kind::Point});
        else if (field == "weight_by")
            names = m_document.parameters({Kind::Number, Kind::Switch});
        else
            names = m_document.parameters({Kind::Number});
        names.insert(names.begin(), std::string{});
        return names;
    }

    void GraphDetails::build(GraphSelection& selection) {
        if (!selection.parameter.empty())
            add_parameter(selection);
        else if (selection.transition && transition(*selection.transition))
            add_transition(*selection.transition);
        else if (selection.items.size() == 1 && machine() && selection.items.front() < machine()->states.size())
            add_state(selection.items.front(), selection);
        else if (selection.items.size() == 1 && node(selection.items.front()))
            add_node(selection.items.front());
        else
            add_graph();
    }

    void GraphDetails::add_name(PropertyList& list, std::function<std::string()> name,
                                std::function<void(const std::string&)> rename) {
        list.add("Name", [name = std::move(name), rename = std::move(rename)](Rml::Element& parent) {
            Fields fields;
            fields.push_back(std::make_unique<TextField>(parent, Binding<std::string>{.get = name, .set = rename},
                                                         Edit::untracked()));
            return fields;
        });
    }

    void GraphDetails::add_row(PropertyList& list, MakeField make) {
        list.add({}, [make = std::move(make)](Rml::Element& parent) { return make(ui::append(parent, "div", "line")); })
            .is_wide = true;
    }

    void GraphDetails::add_model(PropertyList& list, const std::string& label, std::function<std::string()> name,
                                 std::function<void(AnimationGraph&, const resources::AssetId&)> use) {
        list.add_asset(label, "box", std::move(name),
                       [this, use = std::move(use)](const std::string& asset) {
                           const auto extension = std::filesystem::path{asset}.extension();
                           if (extension == ".glb" || extension == ".gltf")
                               m_document.change([&](AnimationGraph& graph) { use(graph, {.name = asset + "#rig"}); });
                       })
            .tip = "Drop a model with a skeleton here";
    }

    void GraphDetails::add_graph() {
        auto& list = m_sheet.add_section("Graph", "workflow", "o").properties;
        add_model(
            list, "Model", [this] { return stem_of(m_document.graph()->model); },
            [](AnimationGraph& graph, const auto& model) { graph.model = model; });
        list.add_group("Clips from other models");
        const auto& more = m_document.graph()->more_clips;
        for (std::size_t i = 0; i < more.size(); ++i)
            add_row(list, [this, i, name = stem_of(more[i])](Rml::Element& parent) {
                ui::append(parent, "div", "grow", name);
                add_remover(parent, "Stop using these clips", [this, i] {
                    m_document.change([i](AnimationGraph& graph) {
                        if (i < graph.more_clips.size())
                            graph.more_clips.erase(graph.more_clips.begin() + static_cast<std::ptrdiff_t>(i));
                    });
                });
                return Fields{};
            });
        add_model(
            list, "Add", [] { return std::string{}; },
            [](AnimationGraph& graph, const auto& model) {
                if (!std::ranges::contains(graph.more_clips, model.name, &resources::AssetId::name))
                    graph.more_clips.push_back(model);
            });
        list.add_note("The clips of another model work when its joints have the same names.");
    }

    void GraphDetails::add_node(const u32 id) {
        const auto& shown = *node(id);
        const auto visual = visual_of_node(shown.body);
        auto& section = m_sheet.add_section(kind_title(shown.body), visual.icon, visual.star_class);
        auto& list = section.properties;
        add_name(
            list, [this, id] { return or_spare(node(id)).name; },
            [this, id](const std::string& name) {
                m_document.change([&](AnimationGraph&) { or_spare(node(id)).name = name; });
            });
        std::visit(
            [&]<typename T>(const T& body) {
                if constexpr (std::is_same_v<T, resources::MachineNode>) {
                    list.add_note("Double-click it to see its states.");
                } else {
                    const PropertyOwner owner{
                        .names_for = [this](const std::string_view field) { return names_for(field); }};
                    m_sheet.add_type(
                        section, *reflection::TypeRegistry::instance().find<T>(),
                        [this, id]() -> void* {
                            auto* now = node(id);
                            return &or_spare(now ? std::get_if<T>(&now->body) : nullptr);
                        },
                        m_edit, owner);
                    if constexpr (requires { body.points; })
                        add_points(list, id);
                    if constexpr (std::is_same_v<T, resources::ClipNode>)
                        add_clip_events(body.clip, id);
                }
            },
            shown.body);
    }

    static f32* point_of(resources::GraphNode* node, const std::size_t pin, const int axis) {
        if (auto* blend = node ? std::get_if<resources::BlendNode>(&node->body) : nullptr)
            return pin < blend->points.size() ? &blend->points[pin] : nullptr;
        auto* plane = node ? std::get_if<resources::PlaneBlendNode>(&node->body) : nullptr;
        if (!plane || pin >= plane->points.size())
            return nullptr;
        return axis == 0 ? &plane->points[pin].x : &plane->points[pin].y;
    }

    class PlaneField final : public Field {
      public:
        using Points = std::function<std::vector<Vector2>*()>;
        using Marker = std::function<std::optional<Vector2>()>;

        PlaneField(Rml::Element& parent, Points points, Marker marker, Edit edit, const std::vector<std::string>& names)
            : m_points(std::move(points)), m_marker(std::move(marker)), m_edit(std::move(edit)),
              m_root(ui::append(parent, "div", "plane")), m_cross(ui::append(m_root, "div", "cross")) {
            for (std::size_t i = 0; i < names.size(); ++i) {
                auto& dot = *m_dots.emplace_back(&ui::append(m_root, "div", "spot"));
                dot.SetAttribute("tip", names[i]);
                ui::on(dot, "dragstart", [this](Rml::Event&) { m_edit.begin(); });
                ui::on(dot, "drag", [this, i](Rml::Event& event) { move(i, ui::mouse_of(event)); });
                ui::on(dot, "dragend", [this](Rml::Event&) {
                    m_edit.commit();
                    fit();
                });
            }
            fit();
            refresh();
        }

        void refresh() override {
            const auto* points = m_points();
            for (std::size_t i = 0; points && i < std::min(points->size(), m_dots.size()); ++i)
                put(*m_dots[i], (*points)[i]);
            const auto now = m_marker();
            m_cross.SetClass("shown", now.has_value());
            if (now)
                put(m_cross, *now);
        }

      private:
        void fit() {
            const auto* points = m_points();
            if (!points || points->empty())
                return;
            m_low = m_high = points->front();
            for (const auto& point : *points) {
                m_low = {std::min(m_low.x, point.x), std::min(m_low.y, point.y)};
                m_high = {std::max(m_high.x, point.x), std::max(m_high.y, point.y)};
            }
            const Vector2 size = m_high - m_low;
            const Vector2 margin{std::max(size.x * 0.2f, 0.1f), std::max(size.y * 0.2f, 0.1f)};
            m_low -= margin;
            m_high += margin;
        }

        void put(Rml::Element& element, const Vector2& point) const {
            const auto percent = [](const f32 value, const f32 low, const f32 high) {
                return std::to_string(std::clamp((value - low) / (high - low), 0.0f, 1.0f) * 100.0f) + "%";
            };
            element.SetProperty("left", percent(point.x, m_low.x, m_high.x));
            element.SetProperty("top", percent(-point.y, -m_high.y, -m_low.y));
        }

        void move(const std::size_t index, const Vector2& mouse) const {
            auto* points = m_points();
            const auto size = ui::size_of(m_root);
            if (!points || index >= points->size() || size.x <= 0.0f || size.y <= 0.0f)
                return;
            const Vector2 share = (mouse - ui::origin_of(m_root)) / size;
            const auto rounded = [](const f32 value) { return std::round(value * 100.0f) / 100.0f; };
            (*points)[index] = {rounded(m_low.x + (m_high.x - m_low.x) * std::clamp(share.x, 0.0f, 1.0f)),
                                rounded(m_high.y - (m_high.y - m_low.y) * std::clamp(share.y, 0.0f, 1.0f))};
        }

        Points m_points;
        Marker m_marker;
        Edit m_edit;
        Rml::Element& m_root;
        Rml::Element& m_cross;
        std::vector<Rml::Element*> m_dots;
        Vector2 m_low{-1.0f, -1.0f};
        Vector2 m_high{1.0f, 1.0f};
    };

    void GraphDetails::add_plane(PropertyList& list, const u32 id) {
        const auto plane = [this, id] {
            auto* now = node(id);
            return now ? std::get_if<resources::PlaneBlendNode>(&now->body) : nullptr;
        };
        const auto* poses = poses_at(*m_document.graph(), m_shown->path);
        std::vector<std::string> names;
        for (const u32 input : node(id)->inputs) {
            const auto* source = poses->find(input);
            names.push_back(source ? title_of(*source) : "Nothing yet");
        }
        list.add({},
                 [this, plane, names](Rml::Element& parent) {
                     const auto points = [plane] {
                         auto* now = plane();
                         return now ? &now->points : nullptr;
                     };
                     const auto marker = [this, plane]() -> std::optional<Vector2> {
                         auto* player = m_player();
                         const auto* now = plane();
                         const auto* x = player && now ? player->parameter(now->x, Kind::Number) : nullptr;
                         const auto* y = player && now ? player->parameter(now->y, Kind::Number) : nullptr;
                         return x && y ? std::optional{Vector2{x->shown_number, y->shown_number}} : std::nullopt;
                     };
                     Fields fields;
                     fields.push_back(std::make_unique<PlaneField>(parent, points, marker, m_edit, names));
                     return fields;
                 })
            .is_wide = true;
    }

    void GraphDetails::add_points(PropertyList& list, const u32 id) {
        const auto& shown = *node(id);
        const auto* poses = poses_at(*m_document.graph(), m_shown->path);
        const int axes = std::holds_alternative<resources::PlaneBlendNode>(shown.body) ? 2 : 1;
        if (axes == 2)
            add_plane(list, id);
        list.add_group("Points");
        for (std::size_t pin = 0; pin < shown.inputs.size(); ++pin) {
            const auto* input = poses->find(shown.inputs[pin]);
            auto& row = list.add(input ? title_of(*input) : "Nothing yet", [this, id, pin, axes](Rml::Element& parent) {
                Fields fields;
                for (int axis = 0; axis < axes; ++axis)
                    fields.push_back(std::make_unique<NumberField>(
                        parent,
                        Binding<f32>{.get = [this, id, pin, axis] { return or_spare(point_of(node(id), pin, axis)); },
                                     .set = [this, id, pin, axis](
                                                const f32& value) { or_spare(point_of(node(id), pin, axis)) = value; }},
                        NumberStyle{.step = 0.05f,
                                    .axis = axes == 1   ? ""
                                            : axis == 0 ? "x"
                                                        : "y"},
                        m_edit));
                add_remover(parent, "Remove this point", [this, id, pin] {
                    m_document.change([&](AnimationGraph&) { remove_pin(or_spare(node(id)), pin); });
                });
                return fields;
            });
            row.is_vector = axes == 2;
        }
        list.add_button("Add a point", [this, id] {
            m_document.change([&](AnimationGraph&) {
                auto& now = or_spare(node(id));
                if (auto* blend = std::get_if<resources::BlendNode>(&now.body))
                    blend->points.push_back(blend->points.empty() ? 0.0f : std::ranges::max(blend->points) + 1.0f);
                else if (auto* plane = std::get_if<resources::PlaneBlendNode>(&now.body))
                    plane->points.push_back({});
                now.fit_inputs();
            });
        });
    }

    void GraphDetails::add_clip_events(const std::string& clip, const u32 id) {
        if (clip.empty())
            return;
        f32 seconds = 600.0f;
        for (const auto* rig : m_document.rigs())
            if (const auto* found = rig->clip(clip)) {
                seconds = found->seconds;
                break;
            }

        auto& list = m_sheet.add_section("Events in " + clip, "flag", "k").properties;
        const auto& events = m_document.graph()->events;
        const auto event = [this](const std::size_t i) -> resources::ClipEvent& {
            auto& all = m_document.graph()->events;
            return or_spare(i < all.size() ? &all[i] : nullptr);
        };
        for (std::size_t i = 0; i < events.size(); ++i)
            if (events[i].clip == clip)
                add_row(list, [this, i, event, seconds](Rml::Element& parent) {
                    Fields fields;
                    fields.push_back(std::make_unique<TextField>(
                        parent,
                        Binding<std::string>{.get = [event, i] { return event(i).name; },
                                             .set = [event, i](const std::string& name) { event(i).name = name; }},
                        m_edit));
                    fields.push_back(std::make_unique<NumberField>(
                        parent,
                        Binding<f32>{.get = [event, i] { return event(i).time; },
                                     .set = [event, i](const f32& time) { event(i).time = time; }},
                        NumberStyle{.step = 0.005f, .max = seconds, .unit = " s"}, m_edit));
                    add_remover(parent, "Remove this event", [this, i] {
                        m_document.change([i](AnimationGraph& graph) {
                            if (i < graph.events.size())
                                graph.events.erase(graph.events.begin() + static_cast<std::ptrdiff_t>(i));
                        });
                    });
                    return fields;
                });
        list.add_button("Add an event", [this, clip, seconds, id] {
            m_document.change([&](AnimationGraph& graph) {
                graph.events.push_back({.clip = clip, .name = "step", .time = phase_of(id) * seconds});
            });
        });
        list.add_note("A script hears it in OnAnimationEvent.");
    }

    void GraphDetails::add_state(const u32 index, GraphSelection& selection) {
        auto& list = m_sheet.add_section("State", "square", "o").properties;
        const auto state = [this, index]() -> resources::GraphState& {
            auto* now = machine();
            return or_spare(now && index < now->states.size() ? &now->states[index] : nullptr);
        };
        add_name(
            list, [state] { return state().name; },
            [this, state](const std::string& name) {
                if (!name.empty())
                    m_document.change([&](AnimationGraph&) { state().name = name; });
            });
        if (machine()->start == index)
            list.add_note("The graph starts here.");
        else
            list.add_button("Start here", [this, index] {
                m_document.change([&](AnimationGraph&) { or_spare(machine()).start = index; });
            });

        list.add_group("Goes to");
        const auto& ways = machine()->transitions;
        for (std::size_t i = 0; i < ways.size(); ++i)
            if (ways[i].from == static_cast<i32>(index))
                list.add_button(machine()->states[static_cast<std::size_t>(ways[i].to)].name,
                                [&selection, i] { selection = {.transition = i}; });
        list.add_note("Drag from the right edge of a state to another one to make a transition.");
    }

    void GraphDetails::add_transition(const std::size_t index) {
        const auto& way = *transition(index);
        const auto& states = machine()->states;
        const auto name_of = [&states](const i32 state) {
            return state == resources::GraphTransition::ANYWHERE ? "Any state"
                                                                 : states[static_cast<std::size_t>(state)].name;
        };
        auto& section = m_sheet.add_section(name_of(way.from) + " to " + name_of(way.to), "arrow-right", "o");
        m_sheet.add_type(
            section, *reflection::TypeRegistry::instance().find<resources::GraphTransition>(),
            [this, index]() -> void* { return &or_spare(transition(index)); }, m_edit);
        add_conditions(section.properties, index);
    }

    static Kind kind_of(const AnimationGraph& graph, const std::string& parameter) {
        const auto* found = graph.parameter(parameter);
        return found ? found->kind : Kind::Number;
    }

    static GraphCondition condition_on(const AnimationGraph& graph, const std::string& parameter) {
        return {.parameter = parameter,
                .test =
                    kind_of(graph, parameter) == Kind::Number ? GraphCondition::Test::Above : GraphCondition::Test::On};
    }

    void GraphDetails::add_conditions(PropertyList& list, const std::size_t index) {
        const auto names = m_document.parameters({Kind::Number, Kind::Switch, Kind::Trigger});
        const auto condition = [this, index](const std::size_t i) -> GraphCondition& {
            auto* way = transition(index);
            return or_spare(way && i < way->conditions.size() ? &way->conditions[i] : nullptr);
        };
        list.add_group("When all of these are true");
        const auto& conditions = transition(index)->conditions;
        for (std::size_t i = 0; i < conditions.size(); ++i)
            add_row(list, [this, index, i, condition, names,
                           kind = kind_of(*m_document.graph(), conditions[i].parameter)](Rml::Element& parent) {
                Fields fields;
                fields.push_back(std::make_unique<ChoiceField>(
                    parent, m_popups, names,
                    Binding<int>{.get =
                                     [condition, i, names] {
                                         return static_cast<int>(std::ranges::find(names, condition(i).parameter) -
                                                                 names.begin());
                                     },
                                 .set =
                                     [this, condition, i, names](const int& name) {
                                         m_document.change([&](AnimationGraph& graph) {
                                             condition(i) = condition_on(graph, names[static_cast<std::size_t>(name)]);
                                         });
                                     }},
                    Edit::untracked()));
                if (kind != Kind::Trigger) {
                    const int first = kind == Kind::Number ? 0 : 2;
                    fields.push_back(std::make_unique<ChoiceField>(
                        parent, m_popups,
                        kind == Kind::Number ? std::vector<std::string>{"above", "below"}
                                             : std::vector<std::string>{"on", "off"},
                        Binding<int>{
                            .get = [condition, i, first] { return static_cast<int>(condition(i).test) - first; },
                            .set =
                                [condition, i, first](const int& test) {
                                    condition(i).test = static_cast<GraphCondition::Test>(test + first);
                                }},
                        m_edit));
                }
                if (kind == Kind::Number)
                    fields.push_back(std::make_unique<NumberField>(
                        parent,
                        Binding<f32>{.get = [condition, i] { return condition(i).value; },
                                     .set = [condition, i](const f32& value) { condition(i).value = value; }},
                        NumberStyle{.step = 0.05f}, m_edit));
                add_remover(parent, "Remove this condition", [this, index, i] {
                    m_document.change([&](AnimationGraph&) {
                        auto& all = or_spare(transition(index)).conditions;
                        if (i < all.size())
                            all.erase(all.begin() + static_cast<std::ptrdiff_t>(i));
                    });
                });
                return fields;
            });

        if (names.empty())
            list.add_note("Add a parameter first, so there is something to ask about.");
        else
            list.add_button("Add a condition", [this, index, first = names.front()] {
                m_document.change([&](AnimationGraph& graph) {
                    or_spare(transition(index)).conditions.push_back(condition_on(graph, first));
                });
            });
        if (conditions.empty())
            list.add_note(transition(index)->waits_for_the_end
                              ? "It leaves when the clip ends."
                              : "It never leaves without a condition, or without waiting for the end.");
    }

    void GraphDetails::add_parameter(GraphSelection& selection) {
        const auto name = selection.parameter;
        const auto* shown = m_document.graph()->parameter(name);
        if (!shown)
            return add_graph();
        const auto parameter = [this, name]() -> GraphParameter& {
            auto* graph = m_document.graph();
            return or_spare(graph ? const_cast<GraphParameter*>(graph->parameter(name)) : nullptr);
        };
        auto& list = m_sheet.add_section("Parameter", "sliders-horizontal", "g").properties;
        add_name(
            list, [name] { return name; },
            [this, name, &selection](const std::string& wanted) {
                if (wanted.empty() || wanted == name || m_document.graph()->parameter(wanted))
                    return;
                m_document.change([&](AnimationGraph& graph) { rename_parameter(graph, name, wanted); });
                selection.parameter = wanted;
            });
        list.add_choice("Kind", KIND_NAMES,
                        {.get = [parameter] { return static_cast<int>(parameter().kind); },
                         .set =
                             [this, parameter](const int& kind) {
                                 m_document.change(
                                     [&](AnimationGraph&) { parameter().kind = static_cast<Kind>(kind); });
                             }},
                        Edit::untracked());

        const auto number = [parameter](f32 GraphParameter::* member) {
            return Binding<f32>{.get = [parameter, member] { return parameter().*member; },
                                .set = [parameter, member](const f32& value) { parameter().*member = value; }};
        };
        if (shown->kind == Kind::Number) {
            list.add_number("Starts at", number(&GraphParameter::number), {.step = 0.05f}, m_edit);
            list.add_number("Smallest", number(&GraphParameter::smallest), {.step = 0.05f}, m_edit);
            list.add_number("Largest", number(&GraphParameter::largest), {.step = 0.05f}, m_edit);
        } else if (shown->kind == Kind::Switch) {
            list.add_switch("Starts on", {.get = [parameter] { return parameter().is_on; },
                                          .set =
                                              [this, parameter](const bool& is_on) {
                                                  m_document.begin();
                                                  parameter().is_on = is_on;
                                                  m_document.commit();
                                              }});
        } else if (shown->kind == Kind::Point) {
            list.add_vector("Starts at",
                            {.get =
                                 [parameter] {
                                     const auto& point = parameter().point;
                                     return Vector4{point.x, point.y, point.z, 0.0f};
                                 },
                             .set = [parameter](const Vector4& to) { parameter().point = {to.x, to.y, to.z}; }},
                            3, {.step = 0.05f}, m_edit);
        }
        if (shown->kind == Kind::Number || shown->kind == Kind::Point)
            list.add_number("Smoothing", number(&GraphParameter::smoothing),
                            {.step = 0.01f, .max = 10.0f, .unit = " s"}, m_edit)
                .tip = "Seconds it takes to follow a new value";
        list.add_button("Delete parameter", [this, name] {
            m_document.change([&](AnimationGraph& graph) {
                std::erase_if(graph.parameters, [&](const auto& parameter) { return parameter.name == name; });
            });
        });
        list.add_note(shown->kind == Kind::Trigger ? "In a script: animator.Trigger(\"" + name + "\")"
                                                   : "In a script: animator.Set(\"" + name + "\", value)");
    }
} // namespace star::editor
