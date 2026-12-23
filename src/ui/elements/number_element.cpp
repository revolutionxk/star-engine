#include "number_element.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/StringUtilities.h>
#include <spdlog/fmt/fmt.h>

#include "star/ui/dom.hpp"

namespace star::ui {
    static f32 drag_speed(const Rml::Event& event) {
        if (event.GetParameter("shift_key", 0) != 0)
            return 10.0f;
        return event.GetParameter("alt_key", 0) != 0 ? 0.1f : 1.0f;
    }

    NumberElement::NumberElement(const Rml::String& tag)
        : PartedElement(tag), m_level(add_part("level")), m_tick(add_part("tick")), m_figure(add_part("figure")) {
        ui::on(*this, "dragend", [this](Rml::Event&) {
            if (!m_was_dragged)
                return;
            SetPseudoClass("scrubbing", false);
            announce("commit");
        });
    }

    void NumberElement::OnAttributeChange(const Rml::ElementAttributes& changed) {
        Element::OnAttributeChange(changed);
        if (changed.count("value") > 0)
            m_value = number("value", 0.0f);
        m_is_stale = true;
    }

    std::string NumberElement::text_of(const f32 value) const {
        return fmt::format("{:.{}f}", value == 0.0f ? 0.0f : value, GetAttribute("decimals", 2));
    }

    void NumberElement::announce(const char* event) {
        DispatchEvent(event, {{"value", Rml::Variant{m_value}}});
    }

    void NumberElement::change_to(f32 value) {
        const f32 min = number("min", 0.0f);
        const f32 max = number("max", 0.0f);
        if (max > min)
            value = std::clamp(value, min, max);
        if (value == m_value && !HasAttribute("mixed"))
            return;
        SetAttribute("value", value);
        announce("change");
    }

    void NumberElement::ProcessDefaultAction(Rml::Event& event) {
        Element::ProcessDefaultAction(event);
        if (m_input)
            return;
        switch (event.GetId()) {
            case Rml::EventId::Mousedown:
                m_was_dragged = false;
                break;
            case Rml::EventId::Dragstart:
                m_was_dragged = true;
                m_dragged_value = m_value;
                m_last_x = mouse_of(event).x;
                SetPseudoClass("scrubbing", true);
                announce("begin");
                break;
            case Rml::EventId::Drag:
                drag(event);
                break;
            case Rml::EventId::Click:
                m_wants_typing = !m_was_dragged;
                break;
            default:
                break;
        }
    }

    void NumberElement::drag(const Rml::Event& event) {
        if (!m_was_dragged)
            return;
        const f32 x = mouse_of(event).x;
        m_dragged_value += (x - m_last_x) / scale_of(*this) * number("step", 0.1f) * drag_speed(event);
        m_last_x = x;
        change_to(m_dragged_value);
    }

    void NumberElement::start_typing() {
        SetPseudoClass("typing", true);
        m_input = &append(*this, "input", "text");
        m_input->SetAttribute("type", "text");
        const std::string text = HasAttribute("mixed") ? "" : text_of(m_value);
        m_input->SetAttribute("value", text);
        ui::on(*m_input, "blur", [this](Rml::Event&) { m_done_typing = true; });
        ui::on(*m_input, "keydown", [this](Rml::Event& event) {
            const int key = event.GetParameter("key_identifier", 0);
            if (key == Rml::Input::KI_ESCAPE)
                m_input->SetAttribute("value", "");
            if (key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_RETURN)
                m_input->Blur();
            event.StopPropagation();
        });
        m_input->Focus();
        static_cast<Rml::ElementFormControlInput*>(m_input)->Select();
    }

    void NumberElement::stop_typing() {
        const auto text = m_input->GetAttribute<Rml::String>("value", {});
        RemoveChild(m_input);
        m_input = nullptr;
        SetPseudoClass("typing", false);

        char* end = nullptr;
        const f32 typed = std::strtof(text.c_str(), &end);
        const bool is_same = text_of(typed) == text_of(m_value) && !HasAttribute("mixed");
        if (end == text.c_str() || !std::isfinite(typed) || is_same)
            return;
        announce("begin");
        change_to(typed);
        announce("commit");
    }

    void NumberElement::show_value() {
        const bool is_mixed = HasAttribute("mixed");
        set_text(m_figure, is_mixed ? "\u2014" : text_of(m_value) + GetAttribute<Rml::String>("unit", {}));
        const f32 min = number("min", 0.0f);
        const f32 max = number("max", 0.0f);
        const f32 filled = max > min && !is_mixed ? std::clamp((m_value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
        m_level.SetProperty("width", fmt::format("{:.2f}%", filled * 100.0f));
        const auto axis = GetAttribute<Rml::String>("axis", {});
        m_tick.SetProperty("display", axis.empty() ? "none" : "block");
        set_text(m_tick, Rml::StringUtilities::ToUpper(axis));
    }

    void NumberElement::OnUpdate() {
        Element::OnUpdate();
        if (std::exchange(m_wants_typing, false) && !m_input)
            start_typing();
        if (std::exchange(m_done_typing, false) && m_input)
            stop_typing();
        if (std::exchange(m_is_stale, false))
            show_value();
    }
} // namespace star::ui
