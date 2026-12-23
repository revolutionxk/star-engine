#include "viewport_panel.hpp"

#include <algorithm>

#include <imgui.h>

namespace star::editor {
    constexpr f32 SMALLEST_SIDE = 32.0f;

    ViewportPanel::ViewportPanel(std::string title, std::string icon, graphics::Device& device)
        : Panel(std::move(title), std::move(icon)),
          m_viewport(std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture, this->title())) {
    }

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
        if (const auto image = m_viewport->color_texture(); image.is_valid())
            ImGui::Image(image.id, size, {0.0f, flip ? 1.0f : 0.0f}, {1.0f, flip ? 0.0f : 1.0f});
        else
            ImGui::Dummy(size);
    }

    void ViewportPanel::draw_labels(const rendering::DebugOverlay& overlay) const {
        const ImVec2 origin = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        for (const auto& [place, color, text] : overlay.labels()) {
            const Vector4 clip = m_viewport->cur_view_proj() * Vector4{place.x, place.y, place.z, 1.0f};
            if (clip.w <= 1e-4f)
                continue;
            const ImVec2 extent = ImGui::CalcTextSize(text.c_str());
            const ImVec2 at{origin.x + (clip.x / clip.w * 0.5f + 0.5f) * size.x - extent.x * 0.5f,
                            origin.y + (0.5f - clip.y / clip.w * 0.5f) * size.y - extent.y * 0.5f};
            auto* canvas = ImGui::GetWindowDrawList();
            canvas->AddRectFilled({at.x - 4.0f, at.y - 2.0f}, {at.x + extent.x + 4.0f, at.y + extent.y + 2.0f},
                                  IM_COL32(0, 0, 0, 150), 3.0f);
            canvas->AddText(at, ImGui::ColorConvertFloat4ToU32({color.r, color.g, color.b, color.a}), text.c_str());
        }
    }
} // namespace star::editor
