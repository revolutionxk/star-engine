#include "viewport_panel.hpp"

#include <algorithm>

#include <imgui.h>

namespace star::editor {
    constexpr f32 SMALLEST_SIDE = 32.0f;

    ViewportPanel::ViewportPanel(std::string title, std::string icon, graphics::Device& device)
        : Panel(std::move(title), std::move(icon)),
          m_viewport(std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture)) {}

    void ViewportPanel::show_in(ui::Model&) {}

    void ViewportPanel::place(const Rect& pixels, const Vector2& settled_size) {
        m_area = pixels;
        if (settled_size.x < SMALLEST_SIDE || settled_size.y < SMALLEST_SIDE)
            return;
        const auto width = static_cast<u32>(settled_size.x);
        const auto height = static_cast<u32>(settled_size.y);
        if (width != m_viewport->width() || height != m_viewport->height())
            m_viewport->resize(width, height);
    }

    void ViewportPanel::draw_image() const {
        const auto room = ImGui::GetContentRegionAvail();
        const auto width = static_cast<f32>(m_viewport->width());
        const auto height = static_cast<f32>(m_viewport->height());
        const f32 cover = std::max(room.x / width, room.y / height);
        const ImVec2 size{width * cover, height * cover};
        const bool flip = m_viewport->needs_uv_y_flip();
        ImGui::SetCursorPos({(room.x - size.x) * 0.5f, (room.y - size.y) * 0.5f});
        ImGui::Image(m_viewport->color_texture().id, size, {0.0f, flip ? 1.0f : 0.0f}, {1.0f, flip ? 0.0f : 1.0f});
    }
} // namespace star::editor
