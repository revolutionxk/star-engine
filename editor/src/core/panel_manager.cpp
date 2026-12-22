#include "panel_manager.hpp"

namespace star::editor {
    void PanelManager::update_all(const f32 dt) const {
        for (const auto& panel : m_panels)
            if (panel->is_open())
                panel->on_update(dt);
    }

    void PanelManager::render_all() const {
        for (const auto& panel : m_panels)
            panel->on_imgui_render();
    }

    void PanelManager::shutdown() {
        for (const auto& panel : m_panels)
            panel->on_detach();
        m_panels.clear();
    }
} // namespace star::editor
