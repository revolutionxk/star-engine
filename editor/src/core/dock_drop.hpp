#pragma once

#include "dock_tree.hpp"

namespace star::editor {
    struct DockDrop {
        u64 leaf{0};
        std::optional<Side> side;
        std::size_t index{0};

        bool operator==(const DockDrop&) const = default;
    };

    [[nodiscard]] std::optional<DockDrop> drop_at(const DockTree& tree, const Vector2& point);

    void drop(DockTree& tree, const DockDrop& place, const std::vector<std::string>& tabs, Vector2 size);

    [[nodiscard]] Rect landing_of(const DockTree& tree, const DockDrop& place, const std::vector<std::string>& tabs,
                                  Vector2 size);
} // namespace star::editor
