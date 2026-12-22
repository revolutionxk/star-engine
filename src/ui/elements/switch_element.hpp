#pragma once

#include "elements.hpp"

namespace star::ui {
    class SwitchElement final : public PartedElement {
      public:
        explicit SwitchElement(const Rml::String& tag);

      protected:
        void OnAttributeChange(const Rml::ElementAttributes& changed) override;
        void ProcessDefaultAction(Rml::Event& event) override;
    };
} // namespace star::ui
