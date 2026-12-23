#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "../core/dock_drop.hpp"
#include "glide.hpp"
#include "panel.hpp"
#include "star/ui/side_window.hpp"

namespace Rml {
    class ElementDocument;
    class Event;
} // namespace Rml

namespace star::editor {
    class Popups;

    class Dock {
      public:
        Dock(ui::Ui& ui, ui::Canvas& canvas, Popups& popups);

        template<typename T, typename... Args>
        T& add(Args&&... args) {
            auto panel = std::make_unique<T>(std::forward<Args>(args)...);
            T& added = *panel;
            insert(std::move(panel));
            return added;
        }

        void attach(Rml::ElementDocument& shell, Rml::ElementDocument& overlay);
        void reload();
        void update(f32 delta_time);

        void show(const Panel& panel);
        void close(const Panel& panel);
        void toggle_maximized(const Panel& panel);
        void use(const nlohmann::json& tree);
        void close_windows();

        [[nodiscard]] bool is_open(const Panel& panel) const;
        [[nodiscard]] std::vector<const Panel*> panels() const;
        [[nodiscard]] const Panel* panel_at(const Vector2& pixel) const;
        [[nodiscard]] Panel* focused() const;
        [[nodiscard]] Vector2 follow(const Vector2& pressed, const Vector2& mouse) const;

        [[nodiscard]] bool is_dragging() const noexcept {
            return m_drag && m_drag->is_lifted;
        }

        void cancel_drag();

        void float_dragged(const bool floats) noexcept {
            m_floats_dragged = floats;
        }

        [[nodiscard]] nlohmann::json layout() const;
        void restore(const nlohmann::json& layout);

      private:
        using Node = DockTree::Node;

        struct Entry {
            std::unique_ptr<Panel> panel;
            Rml::ElementDocument* body{nullptr};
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

        struct Surface {
            DockTree tree;
            std::unique_ptr<ui::SideWindow> window;
            Rml::Element* closer{nullptr};
            Rect area{};
            f32 lead{0.0f};
            f32 trail{0.0f};
            f32 share{1.0f};
            u64 maximized{0};

            [[nodiscard]] bool is_hidden(const Node& leaf) const {
                return maximized != 0 && leaf.id != maximized;
            }

            [[nodiscard]] const Rect& place_of(const Node& leaf) const {
                return leaf.id == maximized ? area : leaf.rect;
            }
        };

        struct Drag {
            std::vector<std::string> tabs;
            std::string active;
            Surface* home{nullptr};
            Vector2 pressed;
            Vector2 mouse;
            Vector2 desktop;
            Vector2 grip;
            Vector2 size;

            bool is_lifted{false};
            Surface* over{nullptr};
            Vector2 point;
            std::optional<DockDrop> place;
            bool is_in_bar{false};

            Surface* carried_window{nullptr};
            Vector2 window_home;
            std::optional<DockTree> tree_before;
        };

        struct Pull {
            u64 split{0};
            std::size_t index{0};
            std::vector<f32> sizes;
            Vector2 pressed;
        };

        struct Divider {
            Surface* surface{nullptr};
            u64 split{0};
            std::size_t index{0};
        };

        struct Landing {
            std::string tab;
            Rect rect;
        };

        void insert(std::unique_ptr<Panel> panel);
        void mount(Entry& entry);
        void close(const std::string& title);
        void toggle_maximized(u64 leaf);
        void press_tab(Rml::Event& event, const std::string& title);
        void open_menu(Rml::Event& event, const std::string& title);
        void float_out(const std::string& title);
        void bring_back(const std::string& title);
        void put_on_main(const std::string& title);

        void listen_to_drag(Rml::Element& handle, std::function<std::vector<std::string>()> tabs);
        void grab(std::vector<std::string> tabs, const Vector2& mouse);
        void find_place();
        void find_place_on(Surface& surface);
        void carry_window(const Vector2& desktop);
        void release();
        [[nodiscard]] const Node* bar_under(const Surface& surface, const Vector2& point) const;

        Surface& open_window(const Vector2& position, const Vector2& size, bool takes_focus);
        void close_empty_windows();
        void reopen_windows();
        void keep_windows_on_top();
        [[nodiscard]] bool can_float() const;
        [[nodiscard]] bool is_title(const Surface& surface, const Vector2& pixel) const;
        [[nodiscard]] ui::Screen screen_of(const Surface& surface) const;
        [[nodiscard]] Vector2 to_desktop(const Surface& surface, const Vector2& point) const;
        [[nodiscard]] Vector2 from_desktop(const Surface& surface, const Vector2& desktop) const;

        void measure();
        void measure(Surface& surface);
        void lay_out(Surface& surface);
        void lay_out_pane(const Surface& surface, const Node& leaf);
        void lay_out_tabs(const Surface& surface, const Node& leaf);
        void lay_out_dragged_tabs();
        void lay_out_dividers();
        void lay_out_mark();
        void place_panels();
        void remove_unused_panes();
        Pane& pane_of(const Node& leaf);
        Rml::Element& divider(std::size_t index);
        void put(Rml::Element& element, const Rect& rect) const;

        [[nodiscard]] Vector2 point_of(const Rml::Event& event) const;
        [[nodiscard]] bool is_carried(const std::string& title) const;
        [[nodiscard]] Entry& entry(const std::string& title);
        [[nodiscard]] const Entry* find_entry(const std::string& title) const;
        [[nodiscard]] Surface* surface_of(const std::string& title) const;
        [[nodiscard]] Surface* surface_of(u64 node) const;
        [[nodiscard]] Surface* surface_under(const Vector2& desktop, const Surface* ignored = nullptr) const;
        [[nodiscard]] Node* leaf_of(const std::string& title) const;
        [[nodiscard]] DockTree new_tree() const;

        [[nodiscard]] Surface& main() const {
            return *m_surfaces.front();
        }

        ui::Ui& m_ui;
        ui::Canvas& m_canvas;
        Popups& m_popups;
        std::vector<std::unique_ptr<Entry>> m_entries;
        std::vector<std::unique_ptr<Surface>> m_surfaces;

        Rml::ElementDocument* m_shell{nullptr};
        Rml::ElementDocument* m_overlay{nullptr};
        Rml::Element* m_mark{nullptr};
        std::map<u64, Pane> m_panes;
        std::vector<Rml::Element*> m_divider_elements;
        std::vector<Divider> m_dividers;
        Glide m_mark_place;

        std::optional<Drag> m_drag;
        std::optional<Pull> m_pull;
        std::optional<Landing> m_landing;

        nlohmann::json m_saved_windows;
        f32 m_scale{1.0f};
        f32 m_share{1.0f};
        f32 m_carry_share{1.0f};
        bool m_is_new{true};
        bool m_are_on_top{false};
        bool m_floats_dragged{false};
    };
} // namespace star::editor
