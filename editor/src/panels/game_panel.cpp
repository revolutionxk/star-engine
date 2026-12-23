#include "game_panel.hpp"

namespace star::editor {
    void GamePanel::show_in(ui::Model& model) {
        model.show("has_camera", m_has_camera);
    }

    void GamePanel::update(const f32 delta_time) {
        m_has_camera = viewport().has_camera();
    }

    void GamePanel::draw(const rendering::DebugOverlay& overlay) const {
        draw_image();
        draw_labels(overlay);
    }
} // namespace star::editor
