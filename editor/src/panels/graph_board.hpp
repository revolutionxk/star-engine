#pragma once

#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "../core/graph_edits.hpp"
#include "../core/rect.hpp"
#include "star/ui/wires.hpp"

namespace star::animation {
    class GraphPlayer;
} // namespace star::animation

namespace star::editor {
    struct GraphSelection {
        std::vector<u32> items;
        std::optional<std::size_t> transition;
        std::string parameter;

        bool operator==(const GraphSelection&) const = default;

        [[nodiscard]] bool has(u32 item) const;
        [[nodiscard]] bool is_empty() const;
    };

    struct BoardHit {
        enum class Kind : u8 {
            Nothing,
            Item,
            Input,
            Exit,
            Transition,
        };

        Kind kind{Kind::Nothing};
        u32 item{0};
        std::size_t index{0};
    };

    class GraphBoard {
      public:
        static constexpr u32 OUTPUT = 0;
        static constexpr u32 ANYWHERE = std::numeric_limits<u32>::max();

        struct Pin {
            std::string name;
            u32 from{0};
        };

        struct Item {
            u32 id{0};
            const char* look{"node"};
            Vector2 place;
            Vector2 size;
            std::string title;
            const char* icon{""};
            const char* color{""};
            std::vector<Pin> pins;
            bool has_exit{true};
            bool is_start{false};
            u64 path{0};
        };

        struct Arrow {
            Vector2 from;
            Vector2 to;
            u32 source{0};
            u32 target{0};
        };

        void show(resources::AnimationGraph& graph, const GraphPath& path);
        void clear();

        [[nodiscard]] const std::vector<Item>& items() const noexcept {
            return m_items;
        }

        [[nodiscard]] const Item* find(u32 id) const;
        [[nodiscard]] BoardHit hit_at(const Vector2& point, bool wants_items_first = false) const;
        [[nodiscard]] Rect bounds(const std::vector<u32>& ids = {}) const;
        [[nodiscard]] std::optional<Rect> bounds(const GraphSelection& selection) const;
        [[nodiscard]] std::vector<u32> inside(const Rect& area) const;
        [[nodiscard]] Vector2 input_place(const Item& item, std::size_t pin) const;
        [[nodiscard]] Vector2 exit_place(const Item& item) const;
        [[nodiscard]] std::vector<ui::Wire> wires(const GraphSelection& selection,
                                                  const animation::GraphPlayer* player) const;

      private:
        void show_poses(const resources::PoseGraph& graph, u64 path);
        void show_machine(const resources::MachineNode& machine, u64 path);

        std::vector<Item> m_items;
        std::vector<Arrow> m_arrows;
        bool m_is_machine{false};
    };
} // namespace star::editor
