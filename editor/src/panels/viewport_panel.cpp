#include "viewport_panel.hpp"

#include <imgui.h>

namespace star::editor {
    constexpr f32 SMALLEST_SIDE = 32.0f;

    ViewportPanel::ViewportPanel(std::string title, std::string icon, graphics::Device& device)
        : Panel(std::move(title), std::move(icon), Region::Center),
          m_viewport(std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture)) {}

    void ViewportPanel::show_in(ui::Model&) {}

    void ViewportPanel::attach(Rml::Element& root) {
        m_root = &root;
    }

    void ViewportPanel::update(const f32) {
        if (!is_visible() || !m_root)
            return;
        m_position = ui::origin_of(*m_root);
        m_size = ui::size_of(*m_root);
        if (m_size.x < SMALLEST_SIDE || m_size.y < SMALLEST_SIDE)
            return;
        const auto width = static_cast<u32>(m_size.x);
        const auto height = static_cast<u32>(m_size.y);
        if (width != m_viewport->width() || height != m_viewport->height())
            m_viewport->resize(width, height);
    }

    bool ViewportPanel::contains(const Vector2& pixel) const {
        return is_visible() && pixel.x >= m_position.x && pixel.y >= m_position.y &&
               pixel.x < m_position.x + m_size.x && pixel.y < m_position.y + m_size.y;
    }

    void ViewportPanel::draw_image() const {
        const bool flip = m_viewport->needs_uv_y_flip();
        ImGui::Image(m_viewport->color_texture().id, ImGui::GetContentRegionAvail(), {0.0f, flip ? 1.0f : 0.0f},
                     {1.0f, flip ? 0.0f : 1.0f});
    }
} // namespace star::editor
