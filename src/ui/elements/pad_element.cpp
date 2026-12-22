#include "pad_element.hpp"

#include <algorithm>

#include <spdlog/fmt/fmt.h>

#include "star/ui/dom.hpp"

namespace star::ui {
    PadElement::PadElement(const Rml::String& tag) : PartedElement(tag), m_thumb(add_part("thumb")) {
        ui::on(*this, "dragend", [this](Rml::Event&) { DispatchEvent("commit", {}); });
    }

    void PadElement::OnAttributeChange(const Rml::ElementAttributes& changed) {
        Element::OnAttributeChange(changed);
        for (const auto& [attribute, property] : {std::pair{"x", "left"}, std::pair{"y", "top"}})
            if (changed.count(attribute) > 0)
                m_thumb.SetProperty(property,
                                    fmt::format("{:.2f}%", std::clamp(number(attribute, 0.0f), 0.0f, 1.0f) * 100.0f));
    }

    void PadElement::ProcessDefaultAction(Rml::Event& event) {
        Element::ProcessDefaultAction(event);
        const bool is_left = event.GetParameter("button", 0) == 0;
        if (event == Rml::EventId::Mousedown && is_left) {
            DispatchEvent("begin", {});
            move_to(mouse_of(event));
        } else if (event == Rml::EventId::Drag) {
            move_to(mouse_of(event));
        } else if (event == Rml::EventId::Click) {
            DispatchEvent("commit", {});
        }
    }

    void PadElement::move_to(const Vector2& mouse) {
        const auto place = mouse - origin_of(*this);
        const auto size = size_of(*this);
        if (size.x <= 0.0f || size.y <= 0.0f)
            return;
        const f32 x = std::clamp(place.x / size.x, 0.0f, 1.0f);
        const f32 y = std::clamp(place.y / size.y, 0.0f, 1.0f);
        DispatchEvent("change", {{"x", Rml::Variant{x}}, {"y", Rml::Variant{y}}, {"value", Rml::Variant{x}}});
    }
} // namespace star::ui
