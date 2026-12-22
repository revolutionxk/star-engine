#include "dock_tree.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

#include <nlohmann/json.hpp>

namespace star::editor {
    using Node = DockTree::Node;

    static f32 extent(const Vector2& size, const bool is_row) {
        return is_row ? size.x : size.y;
    }

    static f32 smallest(const Node& node, const bool is_row) {
        if (!node.is_split())
            return extent(DockTree::MIN_SIZE, is_row);
        const bool adds_up = node.is_row == is_row;
        f32 total = adds_up ? DockTree::GAP * static_cast<f32>(node.children.size() - 1) : 0.0f;
        for (const auto& child : node.children)
            total = adds_up ? total + smallest(*child, is_row) : std::max(total, smallest(*child, is_row));
        return total;
    }

    template<typename Visit>
    static void visit(Node& node, const Visit& action) {
        action(node);
        for (const auto& child : node.children)
            visit(*child, action);
    }

    static void keep_sizes(Node& split) {
        for (const auto& child : split.children)
            if (const f32 current = extent(child->rect.size, split.is_row); current > 0.0f)
                child->size = current;
    }

    static std::size_t index_of(const Node& node) {
        const auto& siblings = node.parent->children;
        const auto it = std::ranges::find(siblings, &node, [](const auto& child) { return child.get(); });
        return static_cast<std::size_t>(it - siblings.begin());
    }

    static f32 spread(std::vector<f32>& sizes, const std::vector<f32>& least, const std::vector<bool>& takes,
                      f32 rest) {
        constexpr f32 ENOUGH = 0.01f;
        while (std::abs(rest) > ENOUGH) {
            const auto can_take = [&](const std::size_t i) { return takes[i] && (rest > 0.0f || sizes[i] > least[i]); };
            f32 weight = 0.0f;
            for (std::size_t i = 0; i < sizes.size(); ++i)
                weight += can_take(i) ? std::max(sizes[i], 1.0f) : 0.0f;
            if (weight <= 0.0f)
                break;
            f32 given = 0.0f;
            for (std::size_t i = 0; i < sizes.size(); ++i) {
                if (!can_take(i))
                    continue;
                const f32 next = std::max(sizes[i] + rest * std::max(sizes[i], 1.0f) / weight, least[i]);
                given += next - sizes[i];
                sizes[i] = next;
            }
            rest -= given;
        }
        return rest;
    }

    static std::unique_ptr<Node> make_node() {
        static u64 last_id = 0;
        auto node = std::make_unique<Node>();
        node->id = ++last_id;
        return node;
    }

    DockTree::DockTree(TabTest is_flexible) : m_root(make_node()), m_is_flexible(std::move(is_flexible)) {}

    static std::unique_ptr<Node> clone(const Node& node, Node* parent) {
        auto copy = std::make_unique<Node>();
        copy->id = node.id;
        copy->parent = parent;
        copy->size = node.size;
        copy->rect = node.rect;
        copy->is_row = node.is_row;
        copy->tabs = node.tabs;
        copy->active = node.active;
        for (const auto& child : node.children)
            copy->children.push_back(clone(*child, copy.get()));
        return copy;
    }

    DockTree DockTree::copy() const {
        DockTree tree{m_is_flexible};
        tree.m_root = clone(*m_root, nullptr);
        return tree;
    }

    std::vector<Node*> DockTree::leaves() const {
        std::vector<Node*> leaves;
        visit(*m_root, [&leaves](Node& node) {
            if (!node.is_split())
                leaves.push_back(&node);
        });
        return leaves;
    }

    Node* DockTree::find(const std::string& tab) const {
        for (auto* leaf : leaves())
            if (std::ranges::contains(leaf->tabs, tab))
                return leaf;
        return nullptr;
    }

    Node* DockTree::find(const u64 id) const {
        const auto all = leaves();
        const auto it = std::ranges::find(all, id, &Node::id);
        return it != all.end() ? *it : nullptr;
    }

    Vector2 DockTree::smallest_size(const Node& node) {
        return {smallest(node, true), smallest(node, false)};
    }

    std::vector<DockTree::Divider> DockTree::dividers() const {
        std::vector<Divider> dividers;
        visit(*m_root, [&dividers](Node& node) {
            for (std::size_t i = 0; i + 1 < node.children.size(); ++i) {
                const auto& before = node.children[i]->rect;
                dividers.push_back({&node, i,
                                    node.is_row ? Rect{{before.right(), before.position.y}, {GAP, before.size.y}}
                                                : Rect{{before.position.x, before.bottom()}, {before.size.x, GAP}}});
            }
        });
        return dividers;
    }

    bool DockTree::is_flexible(const Node& node) const {
        return std::ranges::any_of(node.tabs, m_is_flexible) ||
               std::ranges::any_of(node.children, [this](const auto& child) { return is_flexible(*child); });
    }

    std::unique_ptr<Node>& DockTree::owner_of(const Node& node) {
        return node.parent ? node.parent->children[index_of(node)] : m_root;
    }

    void DockTree::insert(Node& leaf, const std::string& tab, const std::size_t index) {
        leaf.tabs.insert(leaf.tabs.begin() + static_cast<std::ptrdiff_t>(std::min(index, leaf.tabs.size())), tab);
        leaf.active = tab;
    }

    Node& DockTree::split(Node& beside, const Side side, std::vector<std::string> tabs, const f32 size) {
        const bool is_row = is_horizontal(side);
        auto added = make_node();
        added->active = tabs.front();
        added->tabs = std::move(tabs);
        added->size = size;
        auto& leaf = *added;

        if (beside.is_split() && beside.is_row == is_row) {
            keep_sizes(beside);
            added->parent = &beside;
            beside.children.insert(is_before(side) ? beside.children.begin() : beside.children.end(), std::move(added));
            return leaf;
        }

        if (beside.parent && beside.parent->is_row == is_row) {
            auto& row = *beside.parent;
            keep_sizes(row);
            beside.size = std::max(beside.size - size - GAP, 0.0f);
            added->parent = &row;
            const auto place = index_of(beside) + (is_before(side) ? 0 : 1);
            row.children.insert(row.children.begin() + static_cast<std::ptrdiff_t>(place), std::move(added));
            return leaf;
        }

        auto wrapper = make_node();
        wrapper->is_row = is_row;
        wrapper->parent = beside.parent;
        wrapper->size = beside.size;
        wrapper->rect = beside.rect;
        added->parent = wrapper.get();
        auto& owner = owner_of(beside);
        beside.size = std::max(extent(beside.rect.size, is_row) - size - GAP, 0.0f);
        beside.parent = wrapper.get();
        wrapper->children.push_back(std::move(owner));
        wrapper->children.insert(is_before(side) ? wrapper->children.begin() : wrapper->children.end(),
                                 std::move(added));
        owner = std::move(wrapper);
        return leaf;
    }

    void DockTree::remove(const std::string& tab) {
        auto* leaf = find(tab);
        if (!leaf)
            return;
        const auto it = std::ranges::find(leaf->tabs, tab);
        const auto index = static_cast<std::size_t>(it - leaf->tabs.begin());
        leaf->tabs.erase(it);
        if (leaf->tabs.empty())
            drop(*leaf);
        else if (leaf->active == tab)
            leaf->active = leaf->tabs[std::min(index, leaf->tabs.size() - 1)];
    }

    void DockTree::drop(Node& node) {
        node.active.clear();
        if (!node.parent)
            return;
        auto& split = *node.parent;
        split.children.erase(split.children.begin() + static_cast<std::ptrdiff_t>(index_of(node)));
        if (split.children.size() == 1)
            collapse(split);
    }

    void DockTree::collapse(Node& split) {
        auto last = std::move(split.children.front());
        auto* parent = split.parent;
        last->size = split.size;
        last->parent = parent;
        if (!parent || !last->is_split() || parent->is_row != last->is_row) {
            owner_of(split) = std::move(last);
            return;
        }

        const auto place = static_cast<std::ptrdiff_t>(index_of(split));
        parent->children.erase(parent->children.begin() + place);
        for (auto& child : last->children)
            child->parent = parent;
        parent->children.insert(parent->children.begin() + place, std::move_iterator{last->children.begin()},
                                std::move_iterator{last->children.end()});
    }

    static std::vector<std::string> tabs_in(Node& node) {
        std::vector<std::string> tabs;
        visit(node, [&tabs](const Node& inner) { tabs.insert(tabs.end(), inner.tabs.begin(), inner.tabs.end()); });
        return tabs;
    }

    DockTree::Spot DockTree::spot_of(const std::string& tab) const {
        const auto* leaf = find(tab);
        if (!leaf)
            return {};
        if (leaf->tabs.size() > 1) {
            auto mates = leaf->tabs;
            std::erase(mates, tab);
            return {.mates = std::move(mates)};
        }
        if (!leaf->parent)
            return {};

        const auto& split = *leaf->parent;
        const auto index = index_of(*leaf);
        const bool is_last = index + 1 == split.children.size();
        const auto side = split.is_row ? (is_last ? Side::Right : Side::Left) : (is_last ? Side::Bottom : Side::Top);
        const f32 current = extent(leaf->rect.size, split.is_row);
        return {.mates = tabs_in(*split.children[is_last ? index - 1 : index + 1]),
                .side = side,
                .size = current > 0.0f ? current : leaf->size};
    }

    Node* DockTree::smallest_with(const std::vector<std::string>& tabs) const {
        Node* smallest = nullptr;
        for (const auto& tab : tabs) {
            auto* leaf = find(tab);
            if (!leaf)
                continue;
            if (!smallest)
                smallest = leaf;
            while (!std::ranges::contains(tabs_in(*smallest), tab))
                smallest = smallest->parent;
        }
        return smallest;
    }

    bool DockTree::put_back(const std::string& tab, const Spot& spot) {
        if (is_empty()) {
            insert(*m_root, tab, 0);
            return true;
        }
        auto* near = smallest_with(spot.mates);
        if (!near)
            return false;
        if (spot.side)
            split(*near, *spot.side, {tab}, spot.size);
        else if (auto* leaf = near->is_split() ? find(tabs_in(*near).front()) : near)
            insert(*leaf, tab, leaf->tabs.size());
        return true;
    }

    void DockTree::arrange(const Rect& area) {
        place(*m_root, area);
    }

    void DockTree::place(Node& node, const Rect& area) {
        node.rect = area;
        if (!node.is_split())
            return;

        std::vector<f32> sizes;
        std::vector<f32> least;
        std::vector<bool> bends;
        for (const auto& child : node.children) {
            least.push_back(smallest(*child, node.is_row));
            sizes.push_back(std::max(child->size, least.back()));
            bends.push_back(is_flexible(*child));
        }
        const f32 room = extent(area.size, node.is_row) - GAP * static_cast<f32>(node.children.size() - 1);
        const auto total = [&sizes] { return std::accumulate(sizes.begin(), sizes.end(), 0.0f); };
        spread(sizes, least, bends, room - total());
        spread(sizes, least, std::vector<bool>(sizes.size(), true), room - total());
        if (const f32 excess = total(); excess > room + 1.0f)
            for (auto& size : sizes)
                size *= std::max(room, 0.0f) / excess;

        f32 at = extent(area.position, node.is_row);
        for (std::size_t i = 0; i < node.children.size(); ++i) {
            place(*node.children[i], node.is_row ? Rect{{at, area.position.y}, {sizes[i], area.size.y}}
                                                 : Rect{{area.position.x, at}, {area.size.x, sizes[i]}});
            at += sizes[i] + GAP;
        }
    }

    std::vector<f32> DockTree::sizes_of(const Node& split) {
        std::vector<f32> sizes;
        for (const auto& child : split.children)
            sizes.push_back(extent(child->rect.size, split.is_row));
        return sizes;
    }

    void DockTree::move_divider(Node& split, const std::size_t index, std::vector<f32> sizes, const f32 distance) {
        f32 wanted = std::abs(distance);
        f32 taken = 0.0f;
        const auto take_from = [&](const std::size_t i) {
            const f32 spare = std::max(sizes[i] - smallest(*split.children[i], split.is_row), 0.0f);
            const f32 amount = std::min(wanted, spare);
            sizes[i] -= amount;
            wanted -= amount;
            taken += amount;
        };
        if (distance > 0.0f)
            for (auto i = index + 1; i < sizes.size(); ++i)
                take_from(i);
        else
            for (auto i = index + 1; i-- > 0;)
                take_from(i);
        sizes[distance > 0.0f ? index : index + 1] += taken;
        for (std::size_t i = 0; i < sizes.size(); ++i)
            split.children[i]->size = sizes[i];
    }

    void DockTree::equalize(Node& split) {
        const auto sizes = sizes_of(split);
        const f32 share = std::accumulate(sizes.begin(), sizes.end(), 0.0f) / static_cast<f32>(sizes.size());
        for (const auto& child : split.children)
            child->size = share;
    }

    static nlohmann::json write(const Node& node) {
        auto written = nlohmann::json::object();
        written["size"] = node.size;
        if (!node.is_split()) {
            written["tabs"] = node.tabs;
            written["active"] = node.active;
            return written;
        }
        auto& children = written[node.is_row ? "row" : "column"] = nlohmann::json::array();
        for (const auto& child : node.children)
            children.push_back(write(*child));
        return written;
    }

    nlohmann::json DockTree::save() const {
        return write(*m_root);
    }

    static std::unique_ptr<Node> read(const nlohmann::json& layout, const DockTree::TabTest& exists,
                                      std::vector<std::string>& used) {
        if (!layout.is_object())
            return nullptr;
        auto node = make_node();
        if (const auto size = layout.find("size"); size != layout.end() && size->is_number())
            node->size = size->get<f32>();

        if (const auto tabs = layout.find("tabs"); tabs != layout.end() && tabs->is_array()) {
            for (const auto& tab : *tabs) {
                if (!tab.is_string())
                    continue;
                const auto name = tab.get<std::string>();
                if (!exists(name) || std::ranges::contains(used, name))
                    continue;
                used.push_back(name);
                node->tabs.push_back(name);
            }
            if (node->tabs.empty())
                return nullptr;
            const auto active = layout.find("active");
            const auto name = active != layout.end() && active->is_string() ? active->get<std::string>() : "";
            node->active = std::ranges::contains(node->tabs, name) ? name : node->tabs.front();
            return node;
        }

        node->is_row = layout.contains("row");
        const auto children = layout.find(node->is_row ? "row" : "column");
        if (children == layout.end() || !children->is_array())
            return nullptr;
        for (const auto& saved : *children) {
            if (auto child = read(saved, exists, used)) {
                child->parent = node.get();
                node->children.push_back(std::move(child));
            }
        }
        if (node->children.size() > 1)
            return node;
        if (node->children.empty())
            return nullptr;
        auto only = std::move(node->children.front());
        only->parent = nullptr;
        only->size = node->size;
        return only;
    }

    bool DockTree::load(const nlohmann::json& layout, const TabTest& exists) {
        std::vector<std::string> used;
        auto root = read(layout, exists, used);
        if (!root)
            return false;
        m_root = std::move(root);
        return true;
    }
} // namespace star::editor
