#pragma once

#include <functional>
#include <string>
#include <vector>

#include "star/platform/menu.hpp"
#include "star/ui/dom.hpp"

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::editor {
    using platform::MenuItem;

    class Popups {
      public:
        using Closed = std::function<void()>;

        explicit Popups(platform::Window& window) : m_window(window) {}

        void attach(Rml::Element& root) noexcept {
            m_root = &root;
        }

        void open_menu(const Vector2& at, const std::vector<MenuItem>& items, Closed closed = {});
        Rml::Element& open_view(const std::string& name, const Vector2& at, Closed closed = {});
        Rml::Element& open_sheet(const std::string& name, bool can_dismiss, Closed closed = {});

        [[nodiscard]] static std::vector<MenuItem> with_icon_files(std::vector<MenuItem> items);

        void close_above(std::size_t depth);
        void close_top();

        void close_all() {
            close_above(0);
        }

        void update();

        [[nodiscard]] bool is_open() const noexcept {
            return !m_open.empty();
        }

        [[nodiscard]] bool can_dismiss_top() const noexcept {
            return m_open.empty() || m_open.back().can_dismiss;
        }

      private:
        struct Popup {
            Rml::Element* shade{nullptr};
            Rml::Element* body{nullptr};
            Closed closed;
            bool can_dismiss{true};
        };

        Rml::Element* add_shade(const std::string& classes);
        void fill_menu(Rml::Element& menu, const std::vector<MenuItem>& items, std::size_t depth);
        void place(Rml::Element& popup, const Vector2& at) const;
        void close_on_escape(Rml::Element& body);

        platform::Window& m_window;
        Rml::Element* m_root{nullptr};
        std::vector<Popup> m_open;
        std::vector<Rml::Element*> m_leaving;
        bool m_wants_to_close{false};
    };
} // namespace star::editor
