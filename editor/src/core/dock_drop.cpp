#include "dock_drop.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace star::editor {
    constexpr f32 EDGE_REACH = 14.0f;
    constexpr f32 SIDE_SHARE = 0.3f;

    static std::optional<Side> window_edge_at(const Rect& area, const Vector2& point) {
        if (point.y < area.position.y)
            return Side::Top;
        if (point.x < area.position.x + EDGE_REACH)
            return Side::Left;
        if (point.x >= area.right() - EDGE_REACH)
            return Side::Right;
        if (point.y >= area.bottom() - EDGE_REACH)
            return Side::Bottom;
        return std::nullopt;
    }

    static f32 distance(const Rect& rect, const Vector2& point) {
        const Vector2 nearest{std::clamp(point.x, rect.position.x, rect.right()),
                              std::clamp(point.y, rect.position.y, rect.bottom())};
        return nearest.distance_to(point);
    }

    static std::optional<Side> side_at(const DockTree::Node& leaf, const Vector2& point) {
        const auto area = leaf.content();
        const auto smallest = DockTree::smallest_size(leaf);
        const f32 u = (point.x - area.position.x) / std::max(area.size.x, 1.0f);
        const f32 v = (point.y - area.position.y) / std::max(area.size.y, 1.0f);
        const bool can_split_x = leaf.rect.size.x >= smallest.x * 2.0f + DockTree::GAP;
        const bool can_split_y = leaf.rect.size.y >= smallest.y * 2.0f + DockTree::GAP;
        constexpr f32 NEVER = std::numeric_limits<f32>::max();
        const std::array<std::pair<Side, f32>, 4> sides{{{Side::Left, can_split_x ? u : NEVER},
                                                         {Side::Right, can_split_x ? 1.0f - u : NEVER},
                                                         {Side::Top, can_split_y ? v : NEVER},
                                                         {Side::Bottom, can_split_y ? 1.0f - v : NEVER}}};
        const auto& [side, share] = *std::ranges::min_element(sides, {}, &std::pair<Side, f32>::second);
        return share < SIDE_SHARE ? std::optional{side} : std::nullopt;
    }

    std::optional<DockDrop> drop_at(const DockTree& tree, const Vector2& point) {
        if (tree.root().is_split())
            if (const auto side = window_edge_at(tree.root().rect, point))
                return DockDrop{.side = side};

        const auto leaves = tree.leaves();
        const auto* leaf =
            *std::ranges::min_element(leaves, {}, [&point](const auto* node) { return distance(node->rect, point); });
        return DockDrop{.leaf = leaf->id,
                        .side = leaf->tabs.empty() ? std::nullopt : side_at(*leaf, point),
                        .index = leaf->tabs.size()};
    }

    static f32 share_of(const DockTree& tree, const DockTree::Node& beside, const bool is_edge, const Side side,
                        const bool bends, const Vector2& size) {
        const bool is_row = is_horizontal(side);
        const auto along = [is_row](const Vector2& value) { return is_row ? value.x : value.y; };
        const f32 room = along(beside.rect.size) - DockTree::GAP;
        const f32 current = along(size);

        f32 share = room * 0.5f;
        if (is_edge)
            share = current <= room * 0.35f ? current : room * 0.25f;
        else if (!bends && tree.is_flexible(beside))
            share = current <= room * 0.45f ? current : room * 0.35f;
        const f32 least = along(DockTree::MIN_SIZE);
        return std::clamp(share, least, std::max(room - along(DockTree::smallest_size(beside)), least));
    }

    void drop(DockTree& tree, const DockDrop& place, const std::vector<std::string>& tabs, const Vector2 size) {
        const auto is_dropped = [&tabs](const std::string& tab) { return std::ranges::contains(tabs, tab); };
        const bool is_edge = place.leaf == 0;
        if (const auto* leaf = tree.find(place.leaf);
            !is_edge && (!leaf || (!leaf->tabs.empty() && std::ranges::all_of(leaf->tabs, is_dropped))))
            return;

        const auto area = tree.root().rect;
        const auto active = tree.find(tabs.front()) ? tree.find(tabs.front())->active : tabs.front();
        for (const auto& tab : tabs)
            tree.remove(tab);
        tree.arrange(area);

        if (tree.is_empty())
            for (const auto& tab : tabs)
                tree.insert(tree.root(), tab, tree.root().tabs.size());
        else if (auto& beside = is_edge ? tree.root() : *tree.find(place.leaf); place.side) {
            const bool bends = std::ranges::any_of(tabs, [&tree](const auto& tab) { return tree.is_flexible(tab); });
            tree.split(beside, *place.side, tabs, share_of(tree, beside, is_edge, *place.side, bends, size));
        } else
            for (std::size_t i = 0; i < tabs.size(); ++i)
                tree.insert(beside, tabs[i], place.index + i);
        tree.find(tabs.front())->active = is_dropped(active) ? active : tabs.front();
        tree.arrange(area);
    }

    Rect landing_of(const DockTree& tree, const DockDrop& place, const std::vector<std::string>& tabs,
                    const Vector2 size) {
        auto after = tree.copy();
        drop(after, place, tabs, size);
        const auto* leaf = after.find(tabs.front());
        if (!leaf)
            leaf = &after.root();
        return place.side ? leaf->rect : leaf->content();
    }
} // namespace star::editor
