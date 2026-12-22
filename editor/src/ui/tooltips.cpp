#include "tooltips.hpp"

#include <algorithm>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include "star/ui/canvas.hpp"

namespace star::editor {
    static std::string tip_of(Rml::Element& element) {
        const bool is_needed =
            !element.HasAttribute("tip-when-cut") || element.GetScrollWidth() > element.GetClientWidth();
        return is_needed ? element.GetAttribute<Rml::String>("tip", {}) : Rml::String{};
    }

    Tooltips::Tooltips(const ui::Canvas& canvas, Rml::Element& document, Rml::Element& bubble)
        : m_canvas(canvas), m_bubble(bubble) {
        ui::on(document, "mouseover", [this](Rml::Event& event) {
            auto* element = event.GetTargetElement();
            while (element && !element->HasAttribute("tip"))
                element = element->GetParentNode();
            point_at(element);
        });
        ui::on(document, "mousedown", [this](Rml::Event&) { point_at(nullptr); });
        ui::on(document, "mousescroll", [this](Rml::Event&) { point_at(nullptr); });
    }

    void Tooltips::point_at(Rml::Element* element) {
        if (element == m_target)
            return;
        m_target = element;
        m_text.clear();
        if (element) {
            m_text = tip_of(*element);
            m_origin = ui::origin_of(*element);
            m_size = ui::size_of(*element);
        }
        m_waited = m_cooling > 0.0f ? DELAY : 0.0f;
        if (m_shown) {
            m_bubble.SetClass("shown", false);
            m_shown = false;
            m_cooling = WARM_TIME;
        }
    }

    void Tooltips::show() {
        const f32 gap = 6.0f * ui::scale_of(m_bubble);
        ui::set_text(m_bubble, m_text);
        m_bubble.GetOwnerDocument()->UpdateDocument();
        const auto bubble = ui::size_of(m_bubble);
        const auto screen = m_canvas.screen_at(m_origin);
        const f32 left =
            std::max(std::min(m_origin.x, screen.origin.x + screen.size.x - bubble.x - gap), screen.origin.x);
        const f32 below = m_origin.y + m_size.y + gap;
        const bool fits = below + bubble.y < screen.size.y;
        m_bubble.SetProperty("left", std::to_string(static_cast<int>(left)) + "px");
        m_bubble.SetProperty("top",
                             std::to_string(static_cast<int>(fits ? below : m_origin.y - bubble.y - gap)) + "px");
        m_bubble.SetClass("shown", true);
        m_shown = true;
    }

    void Tooltips::update(const f32 delta_time) {
        m_cooling = std::max(m_cooling - delta_time, 0.0f);
        if (!m_target || m_text.empty() || m_shown)
            return;
        m_waited += delta_time;
        if (m_waited >= DELAY)
            show();
    }
} // namespace star::editor
