#include "color_filters.hpp"

#include <utility>

#include <RmlUi/Core/CompiledFilterShader.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/PropertyDictionary.h>
#include <RmlUi/Core/RenderManager.h>

namespace star::ui {
    class NamedFilter final : public Rml::Filter {
      public:
        NamedFilter(Rml::String name, Rml::Dictionary parameters)
            : m_name(std::move(name)), m_parameters(std::move(parameters)) {}

        Rml::CompiledFilter CompileFilter(Rml::Element* element) const override {
            return element->GetRenderManager()->CompileFilter(m_name, m_parameters);
        }

      private:
        Rml::String m_name;
        Rml::Dictionary m_parameters;
    };

    BlendInstancer::BlendInstancer() {
        m_mode = RegisterProperty("mode", "multiply")
                     .AddParser("keyword", "multiply, screen, overlay, darken, lighten, color-dodge, color-burn, "
                                           "hard-light, soft-light, difference, exclusion, plus-lighter, hue, "
                                           "saturation, color, luminosity")
                     .GetId();
        RegisterShorthand("filter", "mode", Rml::ShorthandType::FallThrough);
    }

    Rml::SharedPtr<Rml::Filter> BlendInstancer::InstanceFilter(const Rml::String& name,
                                                               const Rml::PropertyDictionary& properties) {
        const int mode = properties.GetProperty(m_mode)->Get<int>();
        return Rml::MakeShared<NamedFilter>(name, Rml::Dictionary{{"mode", Rml::Variant(mode)}});
    }

    TintInstancer::TintInstancer() {
        m_color = RegisterProperty("color", "white").AddParser("color").GetId();
        RegisterShorthand("filter", "color", Rml::ShorthandType::FallThrough);
    }

    Rml::SharedPtr<Rml::Filter> TintInstancer::InstanceFilter(const Rml::String& name,
                                                              const Rml::PropertyDictionary& properties) {
        const auto color = properties.GetProperty(m_color)->Get<Rml::Colourb>();
        return Rml::MakeShared<NamedFilter>(name, Rml::Dictionary{{"color", Rml::Variant(color)}});
    }
} // namespace star::ui
