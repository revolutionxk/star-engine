#pragma once

#include <RmlUi/Core/Decorator.h>

namespace star::ui {
    class PictureInstancer final : public Rml::DecoratorInstancer {
      public:
        PictureInstancer();

        Rml::SharedPtr<Rml::Decorator> InstanceDecorator(const Rml::String& name,
                                                         const Rml::PropertyDictionary& properties,
                                                         const Rml::DecoratorInstancerInterface& interface) override;

      private:
        Rml::PropertyId m_source{};
        Rml::PropertyId m_use{};
    };
} // namespace star::ui
