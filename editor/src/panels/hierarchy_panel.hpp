#pragma once

#include <string>
#include <unordered_set>
#include <vector>

#include "../core/visuals.hpp"
#include "../ui/panel.hpp"
#include "star/math/math.hpp"
#include "star/platform/menu.hpp"
#include "star/ui/rows.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class HierarchyPanel final : public Panel {
      public:
        HierarchyPanel(EditorWindow& editor, Popups& popups)
            : Panel("Hierarchy", "list-tree"), m_editor(editor), m_popups(popups) {}

        [[nodiscard]] std::string view() const override {
            return "hierarchy";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        struct Row {
            u64 id{0};
            std::string name;
            bool is_prefab{false};
            std::string icon;
            std::string color;
            u32 depth{0};
            bool has_children{false};
            bool is_expanded{false};
            bool is_selected{false};

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("id", &Row::id);
                member("name", &Row::name);
                member("is_prefab", &Row::is_prefab);
                member("icon", &Row::icon);
                member("color", &Row::color);
                member("depth", &Row::depth);
                member("has_children", &Row::has_children);
                member("is_expanded", &Row::is_expanded);
                member("is_selected", &Row::is_selected);
            }
        };

        void collect(const ecs::Entity& parent, u32 depth, std::vector<Row>& rows) const;
        void toggle(u64 id);
        void press(const Rml::Event& event, u64 id, int button);
        void select_up_to(u64 id);
        void release(u64 id);
        void reparent(u64 child, u64 parent);
        void open_menu(const Vector2& at, const ecs::Entity& entity);
        [[nodiscard]] std::vector<platform::MenuItem> prefab_items(const ecs::Entity& entity) const;
        [[nodiscard]] ecs::Entity entity_of(u64 id) const;

        EditorWindow& m_editor;
        Popups& m_popups;
        ui::Value<std::string> m_search;
        ui::Value<std::string> m_hint;
        ui::Value<u64> m_over{0};
        ui::Rows<Row> m_rows;
        std::unordered_set<u64> m_expanded;
        u64 m_last_selected{0};
        u64 m_anchor{0};
        bool m_waits_release{false};
    };
} // namespace star::editor
