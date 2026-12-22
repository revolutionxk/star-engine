#pragma once

#include <string>
#include <utility>

#include "star/core/types.hpp"

namespace Rml {
    class Element;
} // namespace Rml

namespace star::ui {
    class Model;
} // namespace star::ui

namespace star::editor {
    enum class Region : u8 {
        Left,
        Center,
        Bottom,
        Right,
        Count
    };

    class Panel {
      public:
        Panel(std::string title, std::string icon, const Region home)
            : m_title(std::move(title)), m_icon(std::move(icon)), m_home(home) {}

        virtual ~Panel() = default;

        Panel(const Panel&) = delete;
        Panel& operator=(const Panel&) = delete;

        [[nodiscard]] virtual std::string view() const = 0;
        virtual void show_in(ui::Model& model) = 0;

        virtual void attach(Rml::Element& /*root*/) {}

        virtual void update(f32 /*delta_time*/) {}

        [[nodiscard]] virtual bool is_see_through() const {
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

        [[nodiscard]] Region home() const noexcept {
            return m_home;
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
        Region m_home;
        bool m_is_visible{false};
    };
} // namespace star::editor
