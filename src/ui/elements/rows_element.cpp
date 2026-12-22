#include "rows_element.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <spdlog/fmt/fmt.h>

#include "star/ui/dom.hpp"

namespace star::ui {
    RowsElement::RowsElement(const Rml::String& tag) : PartedElement(tag), m_space(add_part("space")) {
        m_space.SetProperty("display", "block");
        m_space.SetProperty("width", "1px");
    }

    f32 RowsElement::row_height() const {
        return std::max(number("row", 20.0f), 1.0f) * scale_of(*this);
    }

    void RowsElement::OnAttributeChange(const Rml::ElementAttributes& changed) {
        Element::OnAttributeChange(changed);
        if (changed.count("count") > 0 || changed.count("row") > 0) {
            m_space.SetProperty("height", fmt::format("{:.1f}dp", number("row", 20.0f) * number("count", 0.0f)));
            m_has_grown = true;
        }
        if (changed.count("reveal") > 0)
            m_to_reveal = GetAttribute("reveal", -1);
    }

    void RowsElement::reveal(const int row) {
        const f32 height = row_height();
        const f32 top = static_cast<f32>(row) * height;
        if (top < GetScrollTop())
            SetScrollTop(top);
        else if (top + height > GetScrollTop() + GetClientHeight())
            SetScrollTop(top + height - GetClientHeight());
    }

    void RowsElement::OnUpdate() {
        Element::OnUpdate();
        if (GetClientHeight() <= 0.0f)
            return;

        const f32 end = GetScrollHeight() - GetClientHeight();
        if (std::exchange(m_has_grown, false) && m_was_at_end && GetAttribute<Rml::String>("stick", {}) == "end")
            SetScrollTop(end);
        else
            m_was_at_end = GetScrollTop() + 2.0f >= end;
        if (const int row = std::exchange(m_to_reveal, -1); row >= 0)
            reveal(row);

        const f32 height = row_height();
        const int first = static_cast<int>(std::max(GetScrollTop(), 0.0f) / height);
        const int visible = static_cast<int>(std::ceil(GetClientHeight() / height)) + 1;
        if (first == m_first && visible == m_visible)
            return;
        m_first = first;
        m_visible = visible;
        DispatchEvent("range", {{"first", Rml::Variant{first}}, {"visible", Rml::Variant{visible}}});
    }
} // namespace star::ui
