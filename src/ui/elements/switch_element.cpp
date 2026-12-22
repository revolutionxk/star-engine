#include "switch_element.hpp"

#include <RmlUi/Core/Input.h>

namespace star::ui {
    SwitchElement::SwitchElement(const Rml::String& tag) : PartedElement(tag) {
        add_part("knob");
    }

    void SwitchElement::OnAttributeChange(const Rml::ElementAttributes& changed) {
        Element::OnAttributeChange(changed);
        if (changed.count("checked") > 0)
            SetPseudoClass("checked", HasAttribute("checked"));
    }

    void SwitchElement::ProcessDefaultAction(Rml::Event& event) {
        Element::ProcessDefaultAction(event);
        const bool is_pressed =
            event == Rml::EventId::Click ||
            (event == Rml::EventId::Keydown && event.GetParameter("key_identifier", 0) == Rml::Input::KI_SPACE);
        if (!is_pressed)
            return;

        const bool is_on = !HasAttribute("checked");
        if (is_on)
            SetAttribute("checked", "");
        else
            RemoveAttribute("checked");
        DispatchEvent("change", {{"value", Rml::Variant{is_on}}});
    }
} // namespace star::ui
