#pragma once

#include "elements.hpp"

namespace star::ui {
    class PadElement final : public PartedElement {
      public:
        explicit PadElement(const Rml::String& tag);

      protected:
        void OnAttributeChange(const Rml::ElementAttributes& changed) override;
        void ProcessDefaultAction(Rml::Event& event) override;

      private:
        void move_to(const Vector2& mouse);

        Rml::Element& m_thumb;
    };
} // namespace star::ui
