#pragma once

#include <vector>

#include <RmlUi/Core/Geometry.h>

#include "star/ui/plot.hpp"

namespace star::ui {
    class PlotElement final : public Rml::Element {
      public:
        using Element::Element;

        void show(std::vector<Vector2> points);

      protected:
        void OnRender() override;
        void OnResize() override;
        void OnPropertyChange(const Rml::PropertyIdSet& changed) override;

      private:
        void draw();

        std::vector<Vector2> m_points;
        Rml::Geometry m_geometry;
        bool m_is_stale{true};
    };
} // namespace star::ui
