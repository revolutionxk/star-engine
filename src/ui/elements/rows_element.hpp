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
        void follow();
        [[nodiscard]] f32 row_height() const;

        Rml::Element& m_space;
        int m_first{-1};
        int m_visible{-1};
        int m_to_reveal{-1};
        f32 m_top{0.0f};
        f32 m_end{-1.0f};
        f64 m_time{0.0};
        bool m_follows{true};
    };
} // namespace star::ui
