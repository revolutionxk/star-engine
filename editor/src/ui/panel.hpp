#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "../core/rect.hpp"
#include "star/platform/input/input.hpp"

namespace Rml {
    class Element;
} // namespace Rml

namespace star::ui {
    class Model;
} // namespace star::ui

namespace star::editor {
    struct EditTools {
        std::function<void()> undo;
        std::function<void()> redo;
        std::function<void()> duplicate;
        std::function<void()> remove;
        std::string undo_label{"Undo"};
        std::string redo_label{"Redo"};
        bool can_undo{false};
        bool can_redo{false};
        bool has_selection{false};
    };

    class Panel {
      public:
        Panel(std::string title, std::string icon) : m_title(std::move(title)), m_icon(std::move(icon)) {}

        virtual ~Panel() = default;

        Panel(const Panel&) = delete;
        Panel& operator=(const Panel&) = delete;

        [[nodiscard]] virtual std::string view() const = 0;
        virtual void show_in(ui::Model& model) = 0;

        virtual void attach(Rml::Element& /*root*/) {}

        virtual void place(const Rect& /*pixels*/, const Vector2& /*settled_size*/) {}

        virtual void update(f32 /*delta_time*/) {}

        [[nodiscard]] virtual bool is_see_through() const {
            return false;
        }

        [[nodiscard]] virtual std::optional<EditTools> edit_tools() {
            return std::nullopt;
        }

        virtual bool press(platform::KeyCode /*key*/) {
            return false;
        }

        [[nodiscard]] virtual int alerts() const {
            return 0;
        }

        [[nodiscard]] const std::string& title() const noexcept {
            return m_title;
        }

        [[nodiscard]] const std::string& icon() const noexcept {
            return m_icon;
        }

        [[nodiscard]] bool is_visible() const noexcept {
            return m_is_visible;
        }

        void set_visible(const bool visible) noexcept {
            m_is_visible = visible;
        }

      private:
        std::string m_title;
        std::string m_icon;
        bool m_is_visible{false};
    };
} // namespace star::editor
