#include "graph_panel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <utility>

#include <RmlUi/Core/ElementDocument.h>

#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/animation/components/animator.hpp"
#include "star/animation/graph_player.hpp"
#include "star/animation/pose.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    using animation::GraphPlayer;
    using platform::MenuItem;
    using resources::AnimationGraph;
    using resources::GraphParameter;
    using ParameterKind = resources::GraphParameter::Kind;

    constexpr std::array ZOOMS{0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.15f, 1.3f, 1.5f};
    constexpr f32 CELL = 10.0f;
    constexpr f32 NARROW = 560.0f;
    constexpr f32 GRID = 40.0f;
    constexpr f32 SMALLEST_GRID = 18.0f;
    constexpr f32 FRAME_MARGIN = 40.0f;
    constexpr f32 START_OF_DRAG = 4.0f;
    constexpr int FRAMES_TO_SETTLE = 3;
    constexpr Vector2 COPY_OFFSET{30.0f, 30.0f};

    static std::vector<MenuItem> with_clips(const std::vector<std::string>& clips,
                                            const std::function<void(const std::string&)>& use) {
        std::vector<MenuItem> items;
        for (const auto& clip : clips)
            items.push_back({.label = clip, .action = [use, clip] { use(clip); }});
        return items;
    }

    static Vector2 on_grid(const Vector2& place) {
        return {std::round(place.x / CELL) * CELL, std::round(place.y / CELL) * CELL};
    }

    GraphPanel::GraphPanel(EditorWindow& editor, PropertyInstancer& instancer, Popups& popups, ColorPicker& colors)
        : Panel("Graph", "workflow"), m_editor(editor), m_instancer(instancer), m_popups(popups),
          m_document(editor.resources(), editor.notifications()),
          m_details(m_document, instancer, popups, colors, [this] { return player(); }) {}

    GraphPanel::~GraphPanel() {
        for (const int key : m_parameter_keys)
            m_instancer.forget(key);
    }

    void GraphPanel::show_in(ui::Model& model) {
        model.show("is_open", m_is_open);
        model.show("is_machine", m_is_machine);
        model.show("has_details", m_has_details);
        model.show("is_narrow", m_is_narrow);
        model.show("is_playing", m_is_playing);
        model.show("is_game", m_is_game);
        model.show("target", m_target_name);
        model.show("state", m_state);
        model.show("zoom", m_zoom);
        model.show("trail", m_trail);
        model.show("boxes", m_boxes);
        model.show("lives", m_lives);
        model.show("parameters", m_parameters);
        m_details.show_in(model);

        model.on("leave", [this](const int depth) { leave_to(static_cast<std::size_t>(depth)); });
        model.on("frame", [this] { frame({}); });
        model.on("play", [this] { m_is_playing = !*m_is_playing; });
        model.on("restart", [this] { rewind_target(); });
        model.on("add", [this](Rml::Event& event) {
            const auto middle = ui::origin_of(*m_board) + ui::size_of(*m_board) * 0.4f;
            m_popups.open_menu(ui::mouse_of(event), add_menu(place_at(middle)));
        });
        model.on("pick_parameter", [this](const std::string& name) { m_selection = {.parameter = name}; });
        model.on("add_parameter", [this](Rml::Event& event) {
            std::vector<MenuItem> items;
            for (const auto& [label, kind] :
                 {std::pair{"Number", ParameterKind::Number}, std::pair{"Switch", ParameterKind::Switch},
                  std::pair{"Trigger", ParameterKind::Trigger}, std::pair{"Point", ParameterKind::Point}})
                items.push_back({.label = label,
                                 .action = [this, kind] { add_parameter(kind); },
                                 .icon = visual_of_parameter(kind).icon});
            m_popups.open_menu(ui::mouse_of(event), items);
        });
    }

    void GraphPanel::attach(Rml::Element& root) {
        m_root = &root;
        m_board = root.QuerySelector(".board");
        m_wires = root.QuerySelector("wires");
        ui::on(*m_board, "mousedown", [this](Rml::Event& event) { press_board(event); });
        ui::on(*m_board, "drag", [this](Rml::Event& event) { drag_board(ui::mouse_of(event)); });
        ui::on(*m_board, "dragend", [this](Rml::Event&) { release_board(); });
        ui::on(*m_board, "dblclick", [this](Rml::Event& event) { double_click(ui::mouse_of(event)); });
        ui::on(*m_board, "mousescroll", [this](Rml::Event& event) { scroll(event); });
        ui::on(*m_board, "mousemove", [this](Rml::Event& event) {
            if (m_side_press)
                pan_with(*m_side_press, ui::mouse_of(event));
        });
        ui::on(*m_board, "mouseup", [this](Rml::Event& event) {
            if (event.GetParameter("button", 0) != 0)
                release_side(ui::mouse_of(event));
            else if (m_gesture && !m_gesture->has_moved)
                release_board();
        });
    }

    void GraphPanel::open(const std::string& asset) {
        const auto graph = m_editor.resources().load_animation_graph({.name = asset});
        if (!graph) {
            m_editor.notifications().error("The animation graph was not opened", describe(graph.error()));
            return;
        }
        if (*graph == m_document.handle())
            return;
        rewind_target();
        m_document.open(*graph);
        m_details.forget();
        m_path.clear();
        m_views.clear();
        m_selection = {};
        m_frames_to_settle = FRAMES_TO_SETTLE;
    }

    std::optional<EditTools> GraphPanel::edit_tools() {
        if (!is_visible() || !m_document.graph())
            return std::nullopt;
        return EditTools{.undo = [this] { m_document.undo(); },
                         .redo = [this] { m_document.redo(); },
                         .duplicate = [this] { duplicate_selection(); },
                         .remove = [this] { remove_selection(); },
                         .can_undo = m_document.can_undo(),
                         .can_redo = m_document.can_redo(),
                         .has_selection = !m_selection.is_empty()};
    }

    bool GraphPanel::press(const platform::KeyCode key) {
        if (key != platform::KeyCode::F || !m_document.graph())
            return false;
        frame(m_selection.items);
        return true;
    }

    resources::PoseGraph* GraphPanel::poses() const {
        auto* graph = m_document.graph();
        return graph ? poses_at(*graph, m_path) : nullptr;
    }

    resources::MachineNode* GraphPanel::machine() const {
        auto* graph = m_document.graph();
        return graph ? machine_at(*graph, m_path) : nullptr;
    }

    f32 GraphPanel::units() const {
        return m_view.zoom * ui::scale_of(*m_board);
    }

    Vector2 GraphPanel::place_at(const Vector2& mouse) const {
        return (mouse - ui::origin_of(*m_board)) / units() + m_view.origin;
    }

    void GraphPanel::press_board(Rml::Event& event) {
        const auto mouse = ui::mouse_of(event);
        if (!m_document.graph())
            return;
        if (const int button = event.GetParameter("button", 0); button != 0) {
            m_side_press = SidePress{.button = button, .pressed = mouse, .view = m_view.origin};
            return;
        }
        const bool adds = event.GetParameter("shift_key", 0) != 0;
        const auto hit = m_layout.hit_at(place_at(mouse));
        Gesture gesture{.pressed = mouse, .mouse = mouse, .item = hit.item, .pin = hit.index, .view = m_view.origin};
        const bool pulls_a_way = machine() && hit.kind == BoardHit::Kind::Item && event.GetParameter("alt_key", 0) != 0;
        if (pulls_a_way || hit.kind == BoardHit::Kind::Exit || hit.kind == BoardHit::Kind::Input) {
            gesture.kind = Gesture::Kind::Wire;
            gesture.starts_at_input = hit.kind == BoardHit::Kind::Input;
        } else if (hit.kind == BoardHit::Kind::Item) {
            gesture.kind = Gesture::Kind::Move;
            if (adds || !m_selection.has(hit.item))
                select_item(hit.item, adds);
        } else if (hit.kind == BoardHit::Kind::Transition) {
            m_selection = {.transition = hit.index};
        } else if (adds) {
            gesture.kind = Gesture::Kind::Frame;
        } else {
            gesture.clears = true;
        }
        gesture.adds = adds;
        m_gesture = std::move(gesture);
    }

    void GraphPanel::select_item(const u32 item, const bool adds) {
        if (!adds) {
            m_selection = {.items = {item}};
            return;
        }
        m_selection.transition.reset();
        m_selection.parameter.clear();
        if (std::erase(m_selection.items, item) == 0)
            m_selection.items.push_back(item);
    }

    void GraphPanel::drag_board(const Vector2& mouse) {
        if (!m_gesture)
            return;
        auto& gesture = *m_gesture;
        gesture.mouse = mouse;
        if (!gesture.has_moved && (mouse - gesture.pressed).length() < START_OF_DRAG * ui::scale_of(*m_board))
            return;
        const Vector2 way = (mouse - gesture.pressed) / units();
        const bool starts = !std::exchange(gesture.has_moved, true);
        switch (gesture.kind) {
            case Gesture::Kind::Pan:
                m_view.origin = gesture.view - way;
                break;
            case Gesture::Kind::Move:
                if (starts) {
                    m_document.begin_move();
                    for (const u32 id : m_selection.items)
                        if (const auto* item = m_layout.find(id))
                            gesture.places[id] = item->place;
                }
                move_items(way);
                break;
            case Gesture::Kind::Wire:
                if (starts && gesture.starts_at_input && poses()) {
                    const auto* item = m_layout.find(gesture.item);
                    const u32 source = item ? item->pins[gesture.pin].from : 0;
                    if (source != 0) {
                        m_document.begin();
                        disconnect(*poses(), source);
                        gesture.item = source;
                        gesture.starts_at_input = false;
                    }
                }
                break;
            case Gesture::Kind::Frame:
                break;
        }
    }

    void GraphPanel::move_items(const Vector2& way) {
        const auto snapped = [&way](const Vector2& from) { return on_grid(from + way); };
        for (const auto& [id, from] : m_gesture->places) {
            if (auto* graph = poses()) {
                if (id == GraphBoard::OUTPUT)
                    graph->output_place = snapped(from);
                else if (auto* node = graph->find(id))
                    node->place = snapped(from);
            } else if (auto* states = machine()) {
                if (id == GraphBoard::ANYWHERE)
                    states->anywhere_place = snapped(from);
                else if (id < states->states.size())
                    states->states[id].place = snapped(from);
            }
        }
    }

    void GraphPanel::release_board() {
        if (!m_gesture)
            return;
        const auto gesture = *m_gesture;
        if (!gesture.has_moved) {
            if (gesture.clears)
                m_selection = {};
            else if (gesture.kind != Gesture::Kind::Pan && !gesture.adds)
                select_item(gesture.item, false);
        } else if (gesture.kind == Gesture::Kind::Move) {
            m_document.commit_move();
        } else if (gesture.kind == Gesture::Kind::Wire) {
            finish_wire();
            m_document.change([](AnimationGraph&) {});
        } else if (gesture.kind == Gesture::Kind::Frame) {
            const Vector2 a = place_at(gesture.pressed), b = place_at(gesture.mouse);
            const Vector2 low{std::min(a.x, b.x), std::min(a.y, b.y)};
            m_selection = {.items = m_layout.inside({low, Vector2{std::abs(a.x - b.x), std::abs(a.y - b.y)}})};
        }
        m_gesture.reset();
    }

    void GraphPanel::finish_wire() {
        const auto gesture = *m_gesture;
        const auto place = place_at(gesture.mouse);
        const auto hit = m_layout.hit_at(place, true);
        if (machine()) {
            const auto from = gesture.item == GraphBoard::ANYWHERE ? resources::GraphTransition::ANYWHERE
                                                                   : static_cast<i32>(gesture.item);
            const bool is_state = hit.kind == BoardHit::Kind::Item && hit.item != GraphBoard::ANYWHERE;
            if (is_state && hit.item != gesture.item)
                m_document.change([&](AnimationGraph&) {
                    m_selection = {.transition = editor::add_transition(*machine(), from, hit.item)};
                });
            else if (hit.kind == BoardHit::Kind::Nothing || hit.kind == BoardHit::Kind::Transition)
                m_popups.open_menu(gesture.mouse, add_menu(place, gesture));
            return;
        }
        const bool is_empty = hit.kind == BoardHit::Kind::Nothing;
        if (is_empty) {
            m_popups.open_menu(gesture.mouse, add_menu(place, gesture));
        } else if (gesture.starts_at_input) {
            if (hit.item != GraphBoard::OUTPUT)
                m_document.change([&](AnimationGraph&) { connect(*poses(), hit.item, gesture.item, gesture.pin); });
        } else if (hit.kind == BoardHit::Kind::Input) {
            m_document.change([&](AnimationGraph&) { connect(*poses(), gesture.item, hit.item, hit.index); });
        }
    }

    void GraphPanel::pan_with(SidePress& press, const Vector2& mouse) {
        const Vector2 way = mouse - press.pressed;
        press.has_moved |= way.length() > START_OF_DRAG * ui::scale_of(*m_board);
        if (press.has_moved)
            m_view.origin = press.view - way / units();
    }

    void GraphPanel::release_side(const Vector2& mouse) {
        const auto press = std::exchange(m_side_press, std::nullopt);
        if (press && !press->has_moved && press->button == ui::RIGHT_BUTTON)
            open_menu(mouse);
    }

    void GraphPanel::double_click(const Vector2& mouse) {
        if (const auto hit = m_layout.hit_at(place_at(mouse), !machine()); hit.kind != BoardHit::Kind::Nothing)
            enter(hit.item);
    }

    void GraphPanel::enter(const u32 item) {
        auto path = m_path;
        path.push_back(item);
        auto* graph = m_document.graph();
        if (!graph || (!machine_at(*graph, path) && !poses_at(*graph, path)))
            return;
        m_views[m_path] = m_view;
        m_path = std::move(path);
        m_selection = {};
        m_gesture.reset();
        if (const auto it = m_views.find(m_path); it != m_views.end())
            m_view = it->second;
        else
            m_frames_to_settle = FRAMES_TO_SETTLE;
    }

    void GraphPanel::leave_to(const std::size_t depth) {
        if (depth >= m_path.size())
            return;
        m_views[m_path] = m_view;
        const u32 left = m_path[depth];
        m_path.resize(depth);
        m_selection = {.items = {left}};
        if (const auto it = m_views.find(m_path); it != m_views.end())
            m_view = it->second;
        else
            m_frames_to_settle = FRAMES_TO_SETTLE;
    }

    void GraphPanel::scroll(Rml::Event& event) {
        event.StopPropagation();
        m_scrolled -= event.GetParameter("wheel_delta_y", 0.0f);
        const int steps = static_cast<int>(m_scrolled);
        if (steps == 0)
            return;
        m_scrolled -= static_cast<f32>(steps);
        const auto now =
            std::ranges::min_element(ZOOMS, {}, [this](const f32 zoom) { return std::abs(zoom - m_view.zoom); });
        const auto next = std::clamp<std::ptrdiff_t>(now - ZOOMS.begin() + std::clamp(steps, -1, 1), 0,
                                                     static_cast<std::ptrdiff_t>(ZOOMS.size()) - 1);
        const auto mouse = ui::mouse_of(event);
        const auto held = place_at(mouse);
        m_view.zoom = ZOOMS[static_cast<std::size_t>(next)];
        m_view.origin += held - place_at(mouse);
    }

    void GraphPanel::frame(const std::vector<u32>& items) {
        const auto size = ui::size_of(*m_board) / ui::scale_of(*m_board);
        const auto bounds = m_layout.bounds(items);
        if (size.x <= 0.0f || bounds.size.x <= 0.0f)
            return;
        const f32 fits =
            std::min((size.x - FRAME_MARGIN * 2.0f) / bounds.size.x, (size.y - FRAME_MARGIN * 2.0f) / bounds.size.y);
        m_view.zoom = ZOOMS.front();
        for (const f32 zoom : ZOOMS)
            if (zoom <= std::min(fits, 1.0f))
                m_view.zoom = zoom;
        m_view.origin = bounds.position + bounds.size * 0.5f - size * (0.5f / m_view.zoom);
    }

    void GraphPanel::keep_selection_in_sight() {
        const f32 width = ui::size_of(*m_board).x / ui::scale_of(*m_board);
        const bool has_shrunk = width < std::exchange(m_board_width, width);
        const auto bounds = has_shrunk ? m_layout.bounds(m_selection) : std::nullopt;
        if (!bounds || m_gesture)
            return;
        const f32 hidden = (bounds->right() - m_view.origin.x) * m_view.zoom + FRAME_MARGIN * 0.5f - width;
        if (hidden > 0.0f)
            m_view.origin.x += hidden / m_view.zoom;
    }

    void GraphPanel::duplicate_selection() {
        if (m_selection.items.empty())
            return;
        std::vector<u32> made;
        m_document.change([&](AnimationGraph&) {
            made = poses() ? duplicate_nodes(*poses(), m_selection.items, COPY_OFFSET)
                           : duplicate_states(*machine(), m_selection.items, COPY_OFFSET);
        });
        m_selection = {.items = std::move(made)};
    }

    void GraphPanel::remove_selection() {
        m_document.change([&](AnimationGraph& graph) {
            if (!m_selection.parameter.empty())
                std::erase_if(graph.parameters,
                              [&](const auto& parameter) { return parameter.name == m_selection.parameter; });
            else if (auto* states = machine(); states && m_selection.transition)
                states->transitions.erase(states->transitions.begin() +
                                          static_cast<std::ptrdiff_t>(*m_selection.transition));
            else if (states)
                remove_states(*states, m_selection.items);
            else if (poses())
                remove_nodes(*poses(), m_selection.items);
        });
        m_selection = {};
    }

    void GraphPanel::add_parameter(const ParameterKind kind) {
        constexpr std::array NAMES{"speed", "is_on", "go", "target"};
        m_document.change([&](AnimationGraph& graph) {
            std::vector<std::string> taken;
            for (const auto& parameter : graph.parameters)
                taken.push_back(parameter.name);
            graph.parameters.push_back({.name = free_name(NAMES[static_cast<std::size_t>(kind)], taken), .kind = kind});
            m_selection = {.parameter = graph.parameters.back().name};
        });
    }

    void GraphPanel::open_menu(const Vector2& mouse) {
        const auto place = place_at(mouse);
        const auto hit = m_layout.hit_at(place, !machine());
        if (hit.kind == BoardHit::Kind::Nothing) {
            m_popups.open_menu(mouse, add_menu(place));
            return;
        }
        if (hit.kind == BoardHit::Kind::Transition) {
            m_selection = {.transition = hit.index};
            m_popups.open_menu(
                mouse, {{.label = "Delete transition", .action = [this] { remove_selection(); }, .icon = "trash-2"}});
            return;
        }
        if (!m_selection.has(hit.item))
            select_item(hit.item, false);
        m_popups.open_menu(mouse, item_menu(hit.item));
    }

    std::vector<MenuItem> GraphPanel::item_menu(const u32 item) {
        std::vector<MenuItem> items;
        auto* states = machine();
        const bool is_state = states && item < states->states.size();
        const auto* node = poses() ? poses()->find(item) : nullptr;
        if (is_state || (node && std::holds_alternative<resources::MachineNode>(node->body)))
            items.push_back({.label = "Open", .action = [this, item] { enter(item); }, .icon = "folder-open"});
        if (states) {
            std::vector<MenuItem> targets;
            for (u32 i = 0; i < states->states.size(); ++i)
                if (i != item)
                    targets.push_back(
                        {.label = states->states[i].name, .action = [this, item, i] {
                             const auto from = item == GraphBoard::ANYWHERE ? resources::GraphTransition::ANYWHERE
                                                                            : static_cast<i32>(item);
                             m_document.change([&](AnimationGraph&) {
                                 m_selection = {.transition = editor::add_transition(*machine(), from, i)};
                             });
                         }});
            items.push_back({.label = "New transition to",
                             .icon = "arrow-right",
                             .enabled = !targets.empty(),
                             .items = std::move(targets)});
        }
        if (is_state && states->start != item)
            items.push_back(
                {.label = "Start here",
                 .action = [this, item] { m_document.change([&](AnimationGraph&) { machine()->start = item; }); },
                 .icon = "flag"});
        if (is_state || node) {
            items.push_back({.label = "Duplicate", .action = [this] { duplicate_selection(); }, .icon = "copy"});
            items.push_back({.label = "Delete", .action = [this] { remove_selection(); }, .icon = "trash-2"});
        }
        return items;
    }

    std::vector<MenuItem> GraphPanel::add_menu(const Vector2& place, std::optional<Gesture> wire) {
        const auto clips = m_document.clips();
        std::vector<MenuItem> items;
        if (machine()) {
            items.push_back({.label = "State",
                             .action = [this, place, wire] { add_state("State", {}, place, wire); },
                             .icon = "square"});
            items.push_back({.label = "State with a clip",
                             .icon = "person-standing",
                             .enabled = !clips.empty(),
                             .items = with_clips(clips, [this, place, wire](const std::string& clip) {
                                 add_state(clip, graph_with_clip(clip), place, wire);
                             })});
            return items;
        }
        for (auto& body : resources::every_node_kind()) {
            const bool is_clip = std::holds_alternative<resources::ClipNode>(body);
            const bool needs_an_input = wire && !wire->starts_at_input;
            if (needs_an_input && (is_clip || std::holds_alternative<resources::MachineNode>(body)))
                continue;
            MenuItem item{.label = kind_title(body),
                          .action = [this, body, place, wire] { add(body, place, wire); },
                          .icon = visual_of_node(body).icon};
            if (is_clip && !clips.empty())
                item.items = with_clips(clips, [this, place, wire](const std::string& clip) {
                    add(resources::ClipNode{.clip = clip}, place, wire);
                });
            items.push_back(std::move(item));
        }
        return items;
    }

    void GraphPanel::add(resources::GraphNodeBody body, const Vector2& place, const std::optional<Gesture>& wire) {
        if (auto* states = std::get_if<resources::MachineNode>(&body); states && states->states.empty())
            editor::add_state(*states, "Idle", {}, {});
        m_document.change([&](AnimationGraph&) {
            auto& graph = *poses();
            const u32 id = add_node(graph, std::move(body), on_grid(place));
            if (wire && wire->starts_at_input)
                connect(graph, id, wire->item, wire->pin);
            else if (wire) {
                const auto next = use_of(graph, wire->item);
                connect(graph, wire->item, id, 0);
                if (next)
                    connect(graph, id, next->first, next->second);
            }
            m_selection = {.items = {id}};
        });
    }

    void GraphPanel::add_state(const std::string& name, resources::PoseGraph graph, const Vector2& place,
                               const std::optional<Gesture>& wire) {
        m_document.change([&](AnimationGraph&) {
            const u32 state = editor::add_state(*machine(), name, on_grid(place), std::move(graph));
            if (wire)
                editor::add_transition(*machine(),
                                       wire->item == GraphBoard::ANYWHERE ? resources::GraphTransition::ANYWHERE
                                                                          : static_cast<i32>(wire->item),
                                       state);
            m_selection = {.items = {state}};
        });
    }

    static bool uses(const ecs::Entity& entity, const Handle<AnimationGraph> graph) {
        const auto* animator = entity.is_valid() ? entity.get<components::Animator>() : nullptr;
        return animator && animator->graph == graph;
    }

    static ecs::Entity user_below(const ecs::Entity& entity, const Handle<AnimationGraph> graph) {
        if (uses(entity, graph))
            return entity;
        for (const auto& child : entity.children())
            if (const auto found = user_below(child, graph); found.is_valid())
                return found;
        return {};
    }

    void GraphPanel::find_target() {
        const auto graph = m_document.handle();
        const auto selected = m_editor.selection().entity();
        auto target = selected.is_valid() ? user_below(selected, graph) : ecs::Entity{};
        for (auto above = selected; !target.is_valid() && above.is_valid(); above = above.parent())
            if (uses(above, graph))
                target = above;
        if (!target.is_valid() && uses(m_target, graph))
            target = m_target;
        if (!target.is_valid())
            m_editor.scene().world().each<const components::Animator>([&](const ecs::Entity& entity, const auto&) {
                if (!target.is_valid() && uses(entity, graph))
                    target = entity;
            });
        if (target != m_target)
            rewind_target();
        m_target = target;
        m_target_name = target.is_valid() ? std::string{target.name()} : std::string{};
    }

    void GraphPanel::rewind_target() {
        if (auto* pose = m_target.is_valid() ? m_target.get_mut<animation::Pose>() : nullptr)
            pose->player.reset();
        m_is_previewed = false;
    }

    GraphPlayer* GraphPanel::player() const {
        const auto* pose = m_target.is_valid() ? m_target.get<animation::Pose>() : nullptr;
        return pose && pose->source.graph == m_document.handle() ? pose->player.get() : nullptr;
    }

    void GraphPanel::keep_path_valid() {
        auto* graph = m_document.graph();
        while (!m_path.empty() && !poses_at(*graph, m_path) && !machine_at(*graph, m_path))
            m_path.pop_back();
    }

    void GraphPanel::keep_selection_valid() {
        std::erase_if(m_selection.items, [this](const u32 item) { return !m_layout.find(item); });
        if (const auto* states = machine();
            m_selection.transition && (!states || *m_selection.transition >= states->transitions.size()))
            m_selection.transition.reset();
        if (!m_selection.parameter.empty() && !m_document.graph()->parameter(m_selection.parameter))
            m_selection.parameter.clear();
    }

    MakeField GraphPanel::field_of(const GraphParameter& parameter) {
        const auto value = [this, name = parameter.name]() -> animation::ParameterValue& {
            static animation::ParameterValue spare;
            auto* now = player();
            auto* found = now ? now->parameter(name) : nullptr;
            if (!found) {
                const auto* graph = m_document.graph();
                const auto* start = graph ? graph->parameter(name) : nullptr;
                spare = start ? animation::ParameterValue{.kind = start->kind,
                                                          .number = start->number,
                                                          .is_on = start->is_on,
                                                          .point = start->point}
                              : animation::ParameterValue{};
            }
            return found ? *found : spare;
        };
        return [value, parameter](Rml::Element& parent) {
            std::vector<std::unique_ptr<Field>> fields;
            const auto edit = Edit::untracked();
            switch (parameter.kind) {
                case ParameterKind::Number:
                    fields.push_back(std::make_unique<NumberField>(
                        parent,
                        Binding<f32>{.get = [value] { return value().number; },
                                     .set = [value](const f32& number) { value().number = number; }},
                        NumberStyle{.step = std::max(parameter.largest - parameter.smallest, 0.1f) / 200.0f,
                                    .min = parameter.smallest,
                                    .max = parameter.largest},
                        edit));
                    break;
                case ParameterKind::Switch:
                    fields.push_back(std::make_unique<SwitchField>(
                        parent,
                        Binding<bool>{.get = [value] { return value().is_on; },
                                      .set = [value](const bool& is_on) { value().is_on = is_on; }},
                        edit));
                    break;
                case ParameterKind::Trigger:
                    fields.push_back(std::make_unique<ButtonField>(parent, "Fire", [value] { value().fire(); }));
                    break;
                case ParameterKind::Point:
                    for (const auto& [axis, member] :
                         {std::pair{"x", &Vector3::x}, std::pair{"y", &Vector3::y}, std::pair{"z", &Vector3::z}})
                        fields.push_back(std::make_unique<NumberField>(
                            parent,
                            Binding<f32>{.get = [value, member] { return value().point.*member; },
                                         .set = [value, member](const f32& to) { value().point.*member = to; }},
                            NumberStyle{.step = 0.02f, .decimals = 1, .axis = axis}, edit));
                    break;
            }
            return fields;
        };
    }

    void GraphPanel::show_parameters() {
        const auto& parameters = m_document.graph()->parameters;
        const auto look = [](const GraphParameter& parameter) {
            return std::tuple{parameter.name, parameter.kind, parameter.smallest, parameter.largest};
        };
        if (!std::ranges::equal(parameters, m_shown_parameters, {}, look, look)) {
            for (const int key : std::exchange(m_parameter_keys, {}))
                m_instancer.forget(key);
            for (const auto& parameter : parameters)
                m_parameter_keys.push_back(m_instancer.keep(field_of(parameter)));
            m_shown_parameters = parameters;
        }
        std::vector<ParameterRow> rows;
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            const auto visual = visual_of_parameter(parameters[i].kind);
            rows.push_back({.key = m_parameter_keys[i],
                            .name = parameters[i].name,
                            .icon = std::string{"/icons/"} + visual.icon + ".svg",
                            .color = visual.star_class,
                            .is_tall = parameters[i].kind == ParameterKind::Point,
                            .is_selected = m_selection.parameter == parameters[i].name});
        }
        m_parameters = std::move(rows);
    }

    void GraphPanel::show_trail() {
        auto* graph = m_document.graph();
        std::vector<std::string> trail{std::filesystem::path{m_document.file()}.stem().string()};
        for (std::size_t depth = 0; depth < m_path.size(); ++depth) {
            const GraphPath above{m_path.begin(), m_path.begin() + static_cast<std::ptrdiff_t>(depth)};
            if (const auto* poses = poses_at(*graph, above))
                trail.push_back(title_of(*poses->find(m_path[depth])));
            else if (const auto* states = machine_at(*graph, above))
                trail.push_back(states->states[m_path[depth]].name);
        }
        m_trail = std::move(trail);
    }

    void GraphPanel::show_board() {
        const auto* now = player();
        const f32 dp = ui::scale_of(*m_board);
        std::vector<Box> boxes;
        std::vector<Live> lives;
        for (const auto& item : m_layout.items()) {
            const auto place = (item.place - m_view.origin) * m_view.zoom;
            Box box{.look = item.look,
                    .title = item.title,
                    .icon = *item.icon ? std::string{"/icons/"} + item.icon + ".svg" : std::string{},
                    .color = item.color,
                    .left = std::round(place.x * dp) / dp,
                    .top = std::round(place.y * dp) / dp,
                    .has_exit = item.has_exit,
                    .is_start = item.is_start,
                    .is_selected = m_selection.has(item.id)};
            for (const auto& pin : item.pins)
                box.pins.push_back({pin.name, pin.from != 0});
            boxes.push_back(std::move(box));
            const auto live = now && item.path != 0 ? now->live(item.path) : animation::LivePart{};
            lives.push_back({std::round(live.weight * 100.0f) / 100.0f, live.phase});
        }
        if (lives.size() < m_lives->size())
            lives.resize(m_lives->size());
        m_lives = std::move(lives);
        m_boxes = std::move(boxes);
        m_zoom = m_view.zoom;

        const f32 scale = units();
        const auto to_board = [&](const Vector2& place) { return (place - m_view.origin) * scale; };
        auto wires = m_layout.wires(m_selection, now);
        if (m_gesture && m_gesture->kind == Gesture::Kind::Wire && m_gesture->has_moved)
            if (const auto* item = m_layout.find(m_gesture->item)) {
                const auto mouse = place_at(m_gesture->mouse);
                const bool is_way = machine() != nullptr;
                const auto held = m_gesture->starts_at_input ? m_layout.input_place(*item, m_gesture->pin)
                                                             : m_layout.exit_place(*item);
                wires.push_back({.from = m_gesture->starts_at_input ? mouse : held,
                                 .to = m_gesture->starts_at_input ? held : mouse,
                                 .is_picked = true,
                                 .shape = is_way ? ui::Wire::Shape::Arrow : ui::Wire::Shape::Curve});
            }
        for (auto& wire : wires) {
            wire.from = to_board(wire.from);
            wire.to = to_board(wire.to);
            wire.width *= std::max(m_view.zoom, 0.6f) * dp;
        }
        f32 step = GRID * scale;
        while (step < SMALLEST_GRID * dp)
            step *= 2.0f;
        ui::show_wires(*m_wires, std::move(wires), {.origin = m_view.origin * -scale, .step = step});
    }

    void GraphPanel::update(const f32 delta_time) {
        if (!m_document.graph()) {
            m_is_open = false;
            m_target = {};
            return;
        }
        m_document.update();
        m_is_open = true;
        if (!is_visible()) {
            if (m_is_previewed)
                rewind_target();
            return;
        }

        find_target();
        m_is_game = m_editor.play_state() != PlayState::Editing;
        if (!*m_is_game && *m_is_playing && m_target.is_valid()) {
            m_editor.simulation().animation().preview(m_target, m_editor.resources(), delta_time);
            m_is_previewed = true;
        }
        const auto* now = player();
        m_state = now ? now->state() : std::string{};

        keep_path_valid();
        m_layout.show(*m_document.graph(), m_path);
        keep_selection_valid();
        m_is_machine = machine() != nullptr;
        m_has_details = !m_selection.is_empty();
        m_is_narrow = ui::size_of(*m_root).x < NARROW * ui::scale_of(*m_root);
        if (m_frames_to_settle > 0) {
            --m_frames_to_settle;
            frame({});
        }
        keep_selection_in_sight();
        if (m_side_press && !m_board->IsPseudoClassSet("hover"))
            m_side_press.reset();
        show_parameters();
        show_trail();
        show_board();
        m_details.update(m_path, m_selection);
    }
} // namespace star::editor
