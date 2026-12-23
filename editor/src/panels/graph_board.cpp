#include "graph_board.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>

#include "../core/visuals.hpp"
#include "star/animation/graph_player.hpp"

namespace star::editor {
    using animation::GraphPlayer;
    using resources::GraphTransition;

    constexpr Vector2 NODE_SIZE{176.0f, 32.0f};
    constexpr Vector2 OUTPUT_SIZE{92.0f, 32.0f};
    constexpr Vector2 STATE_SIZE{150.0f, 40.0f};
    constexpr Vector2 ANYWHERE_SIZE{110.0f, 30.0f};
    constexpr f32 PIN_HEIGHT = 22.0f;
    constexpr f32 PINS_END = 6.0f;
    constexpr f32 REACH = 10.0f;
    constexpr f32 ARROW_REACH = 7.0f;
    constexpr f32 ARROW_GAP = 9.0f;

    bool GraphSelection::has(const u32 item) const {
        return std::ranges::contains(items, item);
    }

    bool GraphSelection::is_empty() const {
        return items.empty() && !transition && parameter.empty();
    }

    void GraphBoard::clear() {
        m_items.clear();
        m_arrows.clear();
        m_is_machine = false;
    }

    void GraphBoard::show(resources::AnimationGraph& graph, const GraphPath& path) {
        clear();
        u64 live = 0;
        for (const u32 step : path)
            live = GraphPlayer::path_of(live, step);
        if (const auto* poses = poses_at(graph, path)) {
            show_poses(*poses, live);
        } else if (const auto* machine = machine_at(graph, path)) {
            m_is_machine = true;
            show_machine(*machine, live);
        }
    }

    void GraphBoard::show_poses(const resources::PoseGraph& graph, const u64 path) {
        m_items.push_back({.id = OUTPUT,
                           .look = "node output",
                           .place = graph.output_place,
                           .size = OUTPUT_SIZE,
                           .title = "Pose",
                           .icon = "person-standing",
                           .color = "g",
                           .pins = {{.name = {}, .from = graph.output}},
                           .has_exit = false});
        for (const auto& node : graph.nodes) {
            const auto visual = visual_of_node(node.body);
            Item item{.id = node.id,
                      .place = node.place,
                      .size = NODE_SIZE,
                      .title = title_of(node),
                      .icon = visual.icon,
                      .color = visual.star_class,
                      .path = GraphPlayer::path_of(path, node.id)};
            for (std::size_t pin = 0; pin < node.inputs.size(); ++pin)
                item.pins.push_back({node.input_name(pin), node.inputs[pin]});
            if (!item.pins.empty())
                item.size.y += static_cast<f32>(item.pins.size()) * PIN_HEIGHT + PINS_END;
            m_items.push_back(std::move(item));
        }
    }

    static Vector2 edge_towards(const GraphBoard::Item& item, const Vector2& from, const Vector2& way) {
        const Vector2 low = item.place - from;
        const Vector2 high = low + item.size;
        const f32 x = way.x > 0.0f ? high.x / way.x : way.x < 0.0f ? low.x / way.x : std::numeric_limits<f32>::max();
        const f32 y = way.y > 0.0f ? high.y / way.y : way.y < 0.0f ? low.y / way.y : std::numeric_limits<f32>::max();
        return from + way * std::max(std::min(x, y), 0.0f);
    }

    void GraphBoard::show_machine(const resources::MachineNode& machine, const u64 path) {
        m_items.push_back({.id = ANYWHERE,
                           .look = "state anywhere",
                           .place = machine.anywhere_place,
                           .size = ANYWHERE_SIZE,
                           .title = "Any state"});
        for (u32 i = 0; i < machine.states.size(); ++i)
            m_items.push_back({.id = i,
                               .look = "state",
                               .place = machine.states[i].place,
                               .size = STATE_SIZE,
                               .title = machine.states[i].name,
                               .is_start = i == machine.start,
                               .path = GraphPlayer::path_of(path, i)});

        std::vector<std::pair<i32, i32>> drawn;
        for (const auto& transition : machine.transitions) {
            const u32 source =
                transition.from == GraphTransition::ANYWHERE ? ANYWHERE : static_cast<u32>(transition.from);
            const auto target = static_cast<u32>(transition.to);
            const auto &from = *find(source), &to = *find(target);
            const Vector2 start = from.place + from.size * 0.5f;
            const Vector2 end = to.place + to.size * 0.5f;
            const f32 length = (end - start).length();
            const Vector2 way = length > 0.0f ? (end - start) * (1.0f / length) : Vector2{1.0f, 0.0f};
            const bool goes_back = std::ranges::any_of(machine.transitions, [&](const auto& other) {
                return other.from == transition.to && other.to == transition.from;
            });
            const std::pair pair{transition.from, transition.to};
            const auto twins = static_cast<f32>(std::ranges::count(drawn, pair));
            drawn.push_back(pair);
            const Vector2 aside = Vector2{-way.y, way.x} * (ARROW_GAP * ((goes_back ? 1.0f : 0.0f) + twins * 2.0f));
            m_arrows.push_back({.from = edge_towards(from, start + aside, way),
                                .to = edge_towards(to, end + aside, way * -1.0f),
                                .source = source,
                                .target = target});
        }
    }

    const GraphBoard::Item* GraphBoard::find(const u32 id) const {
        const auto it = std::ranges::find(m_items, id, &Item::id);
        return it != m_items.end() ? &*it : nullptr;
    }

    Vector2 GraphBoard::input_place(const Item& item, const std::size_t pin) const {
        const f32 down = item.id == OUTPUT && !m_is_machine ? item.size.y * 0.5f
                                                            : NODE_SIZE.y + PIN_HEIGHT * (static_cast<f32>(pin) + 0.5f);
        return item.place + Vector2{0.0f, down};
    }

    Vector2 GraphBoard::exit_place(const Item& item) const {
        return item.place + Vector2{item.size.x, (m_is_machine ? item.size.y : NODE_SIZE.y) * 0.5f};
    }

    static f32 distance_to(const GraphBoard::Arrow& arrow, const Vector2& point) {
        const Vector2 way = arrow.to - arrow.from;
        const f32 share = std::clamp((point - arrow.from).dot(way) / std::max(way.dot(way), 1e-3f), 0.0f, 1.0f);
        return (arrow.from + way * share - point).length();
    }

    BoardHit GraphBoard::hit_at(const Vector2& point, const bool wants_items_first) const {
        using Kind = BoardHit::Kind;
        const auto is_inside = [&point](const Item& item) { return Rect{item.place, item.size}.contains(point); };
        if (!wants_items_first)
            for (const auto& item : m_items | std::views::reverse) {
                if (item.has_exit && (exit_place(item) - point).length() < REACH)
                    return {Kind::Exit, item.id};
                for (std::size_t pin = 0; pin < item.pins.size(); ++pin)
                    if ((input_place(item, pin) - point).length() < REACH)
                        return {Kind::Input, item.id, pin};
            }
        for (const auto& item : m_items | std::views::reverse)
            if (is_inside(item)) {
                if (wants_items_first && !item.pins.empty() && !m_is_machine) {
                    std::size_t nearest = 0;
                    for (std::size_t pin = 1; pin < item.pins.size(); ++pin)
                        if (std::abs(input_place(item, pin).y - point.y) <
                            std::abs(input_place(item, nearest).y - point.y))
                            nearest = pin;
                    return {Kind::Input, item.id, nearest};
                }
                return {Kind::Item, item.id};
            }
        for (std::size_t i = 0; i < m_arrows.size(); ++i)
            if (distance_to(m_arrows[i], point) < ARROW_REACH)
                return {Kind::Transition, 0, i};
        return {};
    }

    Rect GraphBoard::bounds(const std::vector<u32>& ids) const {
        Vector2 low{std::numeric_limits<f32>::max(), std::numeric_limits<f32>::max()};
        Vector2 high = low * -1.0f;
        for (const auto& item : m_items) {
            if (!ids.empty() && !std::ranges::contains(ids, item.id))
                continue;
            low = {std::min(low.x, item.place.x), std::min(low.y, item.place.y)};
            high = {std::max(high.x, item.place.x + item.size.x), std::max(high.y, item.place.y + item.size.y)};
        }
        return low.x <= high.x ? Rect{low, high - low} : Rect{};
    }

    std::optional<Rect> GraphBoard::bounds(const GraphSelection& selection) const {
        if (selection.transition && *selection.transition < m_arrows.size()) {
            const auto& arrow = m_arrows[*selection.transition];
            return Rect{(arrow.from + arrow.to) * 0.5f, {}};
        }
        return selection.items.empty() ? std::nullopt : std::optional{bounds(selection.items)};
    }

    std::vector<u32> GraphBoard::inside(const Rect& area) const {
        std::vector<u32> ids;
        for (const auto& item : m_items)
            if (item.place.x < area.right() && item.place.x + item.size.x > area.position.x &&
                item.place.y < area.bottom() && item.place.y + item.size.y > area.position.y)
                ids.push_back(item.id);
        return ids;
    }

    std::vector<ui::Wire> GraphBoard::wires(const GraphSelection& selection, const GraphPlayer* player) const {
        const auto weight_of = [&](const u32 id) {
            const auto* item = player ? find(id) : nullptr;
            return item ? player->live(item->path).weight : 0.0f;
        };
        std::vector<ui::Wire> wires;
        for (std::size_t i = 0; i < m_arrows.size(); ++i) {
            const auto& arrow = m_arrows[i];
            const f32 source = weight_of(arrow.source);
            const f32 target = weight_of(arrow.target);
            wires.push_back({.from = arrow.from,
                             .to = arrow.to,
                             .glow = source > 0.0f && target > 0.0f ? 1.0f : 0.0f,
                             .is_picked = selection.transition == i,
                             .shape = ui::Wire::Shape::Arrow});
        }
        for (const auto& item : m_items)
            for (std::size_t pin = 0; pin < item.pins.size(); ++pin)
                if (const auto* source = item.pins[pin].from != 0 ? find(item.pins[pin].from) : nullptr)
                    wires.push_back(
                        {.from = exit_place(*source), .to = input_place(item, pin), .glow = weight_of(source->id)});
        return wires;
    }
} // namespace star::editor
