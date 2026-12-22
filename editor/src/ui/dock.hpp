#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "../core/dock_drop.hpp"
#include "glide.hpp"
#include "panel.hpp"

namespace Rml {
    class ElementDocument;
    class Event;
} // namespace Rml

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::editor {
    class Popups;

    class Dock {
      public:
        Dock(ui::Canvas& canvas, Popups& popups);

        template<typename T, typename... Args>
        T& add(Args&&... args) {
            auto panel = std::make_unique<T>(std::forward<Args>(args)...);
            T& added = *panel;
            insert(std::move(panel));
            return added;
        }

        void attach(Rml::ElementDocument& document);
        void reload();
        void update(f32 delta_time);

        void show(const Panel& panel);
        void close(const Panel& panel);
        void toggle_maximized(const Panel& panel);
        void use(const nlohmann::json& tree);

        [[nodiscard]] bool is_open(const Panel& panel) const;
        [[nodiscard]] std::vector<const Panel*> panels() const;
        [[nodiscard]] const Panel* panel_at(const Vector2& pixel) const;

        [[nodiscard]] bool is_dragging() const noexcept {
            return m_drag && m_drag->is_lifted;
        }

        void cancel_drag();

        [[nodiscard]] nlohmann::json layout() const;
        void restore(const nlohmann::json& layout);

      private:
        using Node = DockTree::Node;

        struct Entry {
            std::unique_ptr<Panel> panel;
            Rml::Element* body{nullptr};
            Rml::Element* tab{nullptr};
            Rml::Element* badge{nullptr};
            Rect area{};
            Vector2 settled_size{};
            Glide tab_place;
            DockTree::Spot spot;
            f32 tab_width{0.0f};
            int shown_alerts{0};
        };

        struct Pane {
            Rml::Element* frame{nullptr};
            Rml::Element* pill{nullptr};
            Rml::Element* rim{nullptr};
            Glide place;
            Glide pill_place;
            bool is_used{true};
        };

        struct Drag {
            std::vector<std::string> tabs;
            Vector2 pressed;
            Vector2 mouse;
            Vector2 grip;
            Vector2 size;
            bool is_lifted{false};
            bool is_in_bar{false};
            std::optional<DockDrop> place;
        };

        struct Pull {
            Node* split{nullptr};
            std::size_t index{0};
            std::vector<f32> sizes;
            Vector2 pressed;
        };

        struct Landing {
            std::string tab;
            Rect rect;
        };

        void insert(std::unique_ptr<Panel> panel);
        void mount(Entry& entry);
        void close(const std::string& title);
        void toggle_maximized(u64 leaf);
        void open_menu(Rml::Event& event, const std::string& title);
        void press_tab(Rml::Event& event, const std::string& title);

        void listen_to_drag(Rml::Element& handle, std::function<std::vector<std::string>()> tabs);
        void grab(std::vector<std::string> tabs, const Vector2& mouse);
        void find_place();
        [[nodiscard]] const Node* bar_under(const Vector2& mouse) const;
        void release();

        void measure();
        void lay_out_panes();
        void lay_out_pane(const Node& leaf);
        void lay_out_tabs(const Node& leaf);
        void lay_out_dragged_tabs();
        void lay_out_dividers();
        void lay_out_mark();
        void place_panels();
        Pane& pane_of(const Node& leaf);
        Rml::Element& divider(std::size_t index);
        void put(Rml::Element& element, const Rect& rect) const;

        [[nodiscard]] Vector2 point_of(const Rml::Event& event) const;
        [[nodiscard]] bool is_carried(const std::string& title) const;
        [[nodiscard]] bool is_hidden(const Node& leaf) const;
        [[nodiscard]] Entry& entry(const std::string& title);
        [[nodiscard]] const Entry* find_entry(const std::string& title) const;
        [[nodiscard]] DockTree new_tree() const;

        ui::Canvas& m_canvas;
        Popups& m_popups;
        std::vector<std::unique_ptr<Entry>> m_entries;
        DockTree m_tree;
        u64 m_maximized{0};

        Rml::ElementDocument* m_document{nullptr};
        Rml::Element* m_mark{nullptr};
        std::map<u64, Pane> m_panes;
        std::vector<Rml::Element*> m_divider_elements;
        std::vector<DockTree::Divider> m_dividers;
        Glide m_mark_place;

        std::optional<Drag> m_drag;
        std::optional<Pull> m_pull;
        std::optional<Landing> m_landing;

        Rect m_area{};
        f32 m_scale{1.0f};
        f32 m_share{1.0f};
        f32 m_carry_share{1.0f};
        bool m_is_new{true};
    };
} // namespace star::editor
