#pragma once

#include "elements.hpp"

namespace star::ui {
    class RowsElement final : public PartedElement {
      public:
        explicit RowsElement(const Rml::String& tag);

      protected:
        void OnUpdate() override;
        void OnAttributeChange(const Rml::ElementAttributes& changed) override;

      private:
        void reveal(int row);
        [[nodiscard]] f32 row_height() const;

        Rml::Element& m_space;
        int m_first{-1};
        int m_visible{-1};
        int m_to_reveal{-1};
        bool m_was_at_end{true};
        bool m_has_grown{false};
    };
} // namespace star::ui
