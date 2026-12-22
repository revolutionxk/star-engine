#pragma once

#include <array>

#include "elements.hpp"

namespace star::ui {
    class GraphElement final : public PartedElement {
      public:
        using PartedElement::PartedElement;

      protected:
        void OnUpdate() override;
        void OnRender() override;

      private:
        static constexpr std::size_t SAMPLES = 160;

        std::array<f32, SAMPLES> m_values{};
        std::size_t m_next{0};
    };
} // namespace star::ui
