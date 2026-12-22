#pragma once

#include <RmlUi/Core/Element.h>

#include "star/math/math.hpp"

namespace star::editor {
    class TabLine final : public Rml::Element {
      public:
        using Element::Element;

      protected:
        void OnUpdate() override;

      private:
        Vector2 m_shown{-1.0f, -1.0f};
    };
} // namespace star::editor
