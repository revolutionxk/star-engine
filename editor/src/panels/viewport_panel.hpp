#pragma once

#include <memory>

#include "../ui/panel.hpp"
#include "star/rendering/viewport.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    class ViewportPanel : public Panel {
      public:
        ViewportPanel(std::string title, std::string icon, graphics::Device& device);

        void show_in(ui::Model& model) override;
        void attach(Rml::Element& root) override;
        void update(f32 delta_time) override;

        [[nodiscard]] bool is_see_through() const override {
            return true;
        }

        [[nodiscard]] rendering::Viewport& viewport() const noexcept {
            return *m_viewport;
        }

        [[nodiscard]] const Vector2& position() const noexcept {
            return m_position;
        }

        [[nodiscard]] const Vector2& size() const noexcept {
            return m_size;
        }

        [[nodiscard]] bool contains(const Vector2& pixel) const;

      protected:
        void draw_image() const;

      private:
        Rml::Element* m_root{nullptr};
        std::unique_ptr<rendering::Viewport> m_viewport;
        Vector2 m_position{};
        Vector2 m_size{};
    };
} // namespace star::editor
