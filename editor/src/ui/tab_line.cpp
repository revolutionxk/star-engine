#include "tab_line.hpp"

#include <spdlog/fmt/fmt.h>

#include "star/ui/dom.hpp"

namespace star::editor {
    void TabLine::OnUpdate() {
        Element::OnUpdate();
        auto& tabs = *GetParentNode();
        auto* active = tabs.QuerySelector(".active");
        const f32 scale = ui::scale_of(*this);
        const Vector2 span =
            active ? Vector2{(ui::origin_of(*active).x - ui::origin_of(tabs).x) / scale, ui::size_of(*active).x / scale}
                   : Vector2{};
        if (span == m_shown)
            return;
        m_shown = span;
        SetProperty("left", fmt::format("{:.1f}dp", span.x));
        SetProperty("width", fmt::format("{:.1f}dp", span.y));
    }
} // namespace star::editor
