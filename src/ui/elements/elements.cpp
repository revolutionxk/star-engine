#include "elements.hpp"

#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Factory.h>

#include "graph_element.hpp"
#include "number_element.hpp"
#include "pad_element.hpp"
#include "plot_element.hpp"
#include "rows_element.hpp"
#include "switch_element.hpp"
#include "wires_element.hpp"

namespace star::ui {
    template<typename T>
    static void add_element(const char* tag) {
        static Rml::ElementInstancerGeneric<T> instancer;
        Rml::Factory::RegisterElementInstancer(tag, &instancer);
    }

    void register_elements() {
        add_element<GraphElement>("graph");
        add_element<NumberElement>("number");
        add_element<PadElement>("pad");
        add_element<PlotElement>("plot");
        add_element<RowsElement>("rows");
        add_element<SwitchElement>("switch");
        add_element<WiresElement>("wires");
    }

    void PartedElement::SetInnerRML(const Rml::String& rml) {
        while (GetNumChildren() > m_parts)
            RemoveChild(GetLastChild());
        if (!rml.empty())
            Rml::Factory::InstanceElementText(this, rml);
    }

    void PartedElement::GetInnerRML(Rml::String&) const {}

    Rml::Element& PartedElement::add_part(const char* tag) {
        ++m_parts;
        return *AppendChild(Rml::Factory::InstanceElement(this, "*", tag, Rml::XMLAttributes()));
    }

    f32 PartedElement::number(const char* attribute, const f32 fallback) const {
        return GetAttribute(attribute, fallback);
    }
} // namespace star::ui
