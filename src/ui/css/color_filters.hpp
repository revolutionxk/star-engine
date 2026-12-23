#pragma once

#include <RmlUi/Core/Filter.h>

namespace star::ui {
    class BlendInstancer final : public Rml::FilterInstancer {
      public:
        BlendInstancer();

        Rml::SharedPtr<Rml::Filter> InstanceFilter(const Rml::String& name,
                                                   const Rml::PropertyDictionary& properties) override;

      private:
        Rml::PropertyId m_mode{};
    };

    class TintInstancer final : public Rml::FilterInstancer {
      public:
        TintInstancer();

        Rml::SharedPtr<Rml::Filter> InstanceFilter(const Rml::String& name,
                                                   const Rml::PropertyDictionary& properties) override;

      private:
        Rml::PropertyId m_color{};
    };
} // namespace star::ui
