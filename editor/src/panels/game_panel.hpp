#pragma once

#include "star/ui/model.hpp"
#include "viewport_panel.hpp"

namespace star::editor {
    class GamePanel final : public ViewportPanel {
      public:
        explicit GamePanel(graphics::Device& device) : ViewportPanel("Game", "gamepad-2", device) {}

        [[nodiscard]] std::string view() const override {
            return "game";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;
        void draw(const rendering::DebugOverlay& overlay) const;

      private:
        ui::Value<bool> m_has_camera{true};
    };
} // namespace star::editor
