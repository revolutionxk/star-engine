#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "rect.hpp"

namespace star::editor {
    enum class Side : u8 {
        Left,
        Right,
        Top,
        Bottom
    };

    [[nodiscard]] constexpr bool is_horizontal(const Side side) {
        return side == Side::Left || side == Side::Right;
    }

    [[nodiscard]] constexpr bool is_before(const Side side) {
        return side == Side::Left || side == Side::Top;
    }

    class DockTree {
      public:
        static constexpr f32 GAP = 7.0f;
        static constexpr f32 BAR = 34.0f;
        static constexpr Vector2 MIN_SIZE{120.0f, 76.0f};

        struct Node {
            u64 id{0};
            Node* parent{nullptr};
            f32 size{0.0f};
            Rect rect{};

            bool is_row{false};
            std::vector<std::unique_ptr<Node>> children;

            std::vector<std::string> tabs;
            std::string active;

            [[nodiscard]] bool is_split() const noexcept {
                return !children.empty();
            }

            [[nodiscard]] Rect bar() const {
                return {rect.position, {rect.size.x, BAR}};
            }

            [[nodiscard]] Rect content() const {
                return {{rect.position.x, rect.position.y + BAR}, {rect.size.x, rect.size.y - BAR}};
            }
        };

        struct Divider {
            Node* split{nullptr};
            std::size_t index{0};
            Rect rect{};
        };

        struct Spot {
            std::vector<std::string> mates;
            std::optional<Side> side;
            f32 size{0.0f};
        };

        using TabTest = std::function<bool(const std::string&)>;

        explicit DockTree(TabTest is_flexible);

        [[nodiscard]] DockTree copy() const;

        [[nodiscard]] Node& root() const noexcept {
            return *m_root;
        }

        [[nodiscard]] bool is_empty() const noexcept {
            return !m_root->is_split() && m_root->tabs.empty();
        }

        [[nodiscard]] Node* find(const std::string& tab) const;
        [[nodiscard]] Node* find(u64 id) const;
        [[nodiscard]] static Vector2 smallest_size(const Node& node);
        [[nodiscard]] std::vector<Node*> leaves() const;
        [[nodiscard]] std::vector<Divider> dividers() const;
        [[nodiscard]] bool is_flexible(const Node& node) const;

        [[nodiscard]] bool is_flexible(const std::string& tab) const {
            return m_is_flexible(tab);
        }

        void insert(Node& leaf, const std::string& tab, std::size_t index);
        Node& split(Node& beside, Side side, std::vector<std::string> tabs, f32 size);
        void remove(const std::string& tab);

        [[nodiscard]] Spot spot_of(const std::string& tab) const;
        bool put_back(const std::string& tab, const Spot& spot);

        void arrange(const Rect& area);
        [[nodiscard]] static std::vector<f32> sizes_of(const Node& split);
        static void move_divider(Node& split, std::size_t index, std::vector<f32> sizes, f32 distance);
        static void equalize(Node& split);

        [[nodiscard]] nlohmann::json save() const;
        [[nodiscard]] bool load(const nlohmann::json& layout, const TabTest& exists);

      private:
        [[nodiscard]] Node* smallest_with(const std::vector<std::string>& tabs) const;
        [[nodiscard]] std::unique_ptr<Node>& owner_of(const Node& node);
        void place(Node& node, const Rect& area);
        void drop(Node& node);
        void collapse(Node& split);

        std::unique_ptr<Node> m_root;
        TabTest m_is_flexible;
    };
} // namespace star::editor
