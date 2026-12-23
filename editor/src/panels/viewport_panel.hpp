#pragma once

#include <memory>

#include "../ui/panel.hpp"
#include "star/rendering/debug_overlay.hpp"
#include "star/rendering/viewport.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    class ViewportPanel : public Panel {
      public:
        ViewportPanel(std::string title, std::string icon, graphics::Device& device);

        void show_in(ui::Model& model) override;
        void place(const Rect& pixels, const Vector2& settled_size) override;

        [[nodiscard]] bool is_see_through() const override {
            return true;
        }

        [[nodiscard]] rendering::Viewport& viewport() const noexcept {
            return *m_viewport;
        }

        [[nodiscard]] const Rect& area() const noexcept {
            return m_area;
        }

        [[nodiscard]] bool contains(const Vector2& pixel) const {
            return is_visible() && m_area.contains(pixel);
        }

        [[nodiscard]] Ray ray_through(const Vector2& pixel) const {
            return m_viewport->ray_through((pixel - m_area.position) / m_area.size);
        }

      protected:
        void draw_image() const;
        void draw_labels(const rendering::DebugOverlay& overlay) const;

      private:
        std::unique_ptr<rendering::Viewport> m_viewport;
        Rect m_area{};
    };
} // namespace star::editor
