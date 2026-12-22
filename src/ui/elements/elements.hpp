#pragma once

#include <RmlUi/Core/Element.h>

#include "star/math/math.hpp"

namespace star::ui {
    class PartedElement : public Rml::Element {
      public:
        using Element::Element;

        void SetInnerRML(const Rml::String& rml) override;
        void GetInnerRML(Rml::String& content) const override;

      protected:
        Rml::Element& add_part(const char* tag);
        [[nodiscard]] f32 number(const char* attribute, f32 fallback) const;

      private:
        int m_parts{0};
    };

    void register_elements();
} // namespace star::ui
