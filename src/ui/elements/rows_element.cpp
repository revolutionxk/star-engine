#include "rows_element.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/SystemInterface.h>
#include <spdlog/fmt/fmt.h>

#include "star/ui/dom.hpp"

namespace star::ui {
    constexpr f32 GLIDE_SPEED = 16.0f;

    RowsElement::RowsElement(const Rml::String& tag) : PartedElement(tag), m_space(add_part("space")) {
        m_space.SetProperty("display", "block");
        m_space.SetProperty("width", "1px");
    }

    f32 RowsElement::row_height() const {
        return std::max(number("row", 20.0f), 1.0f) * scale_of(*this);
    }

    void RowsElement::OnAttributeChange(const Rml::ElementAttributes& changed) {
        Element::OnAttributeChange(changed);
        if (changed.count("count") > 0 || changed.count("row") > 0)
            m_space.SetProperty("height", fmt::format("{:.1f}dp", number("row", 20.0f) * number("count", 0.0f)));
        if (changed.count("reveal") > 0)
            m_to_reveal = GetAttribute("reveal", -1);
    }

    void RowsElement::follow() {
        const f32 end = std::max(GetScrollHeight() - GetClientHeight(), 0.0f);
        const f32 top = GetScrollTop();
        const f64 now = Rml::GetSystemInterface()->GetElapsedTime();
        const auto elapsed = static_cast<f32>(now - std::exchange(m_time, now));

        if (top < m_top && end >= m_end)
            m_follows = false;
        else if (top + 2.0f >= end)
            m_follows = true;
        if (m_follows && top < end) {
            const bool has_just_opened = m_end <= 0.0f && end > GetClientHeight();
            const bool jumps = has_just_opened || GetContext()->IsThemeActive("still");
            const f32 share = jumps ? 1.0f : 1.0f - std::exp(-elapsed * GLIDE_SPEED);
            SetScrollTop(std::min(top + std::max((end - top) * share, 1.0f), end));
        }
        m_top = GetScrollTop();
        m_end = end;
        SetPseudoClass("behind", !m_follows);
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
        if (GetClientHeight() <= 0.0f) {
            m_end = -1.0f;
            return;
        }

        const bool sticks = GetAttribute<Rml::String>("stick", {}) == "end";
        if (const int row = std::exchange(m_to_reveal, -1);
            sticks && row + 1 >= static_cast<int>(number("count", 0.0f)))
            m_follows = true;
        else if (row >= 0)
            reveal(row);
        if (sticks)
            follow();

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
