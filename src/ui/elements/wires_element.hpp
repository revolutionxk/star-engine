#pragma once

#include <vector>

#include <RmlUi/Core/Geometry.h>

#include "elements.hpp"
#include "star/ui/wires.hpp"

namespace star::ui {
    class WiresElement final : public Rml::Element {
      public:
        using Element::Element;

        void show(std::vector<Wire> wires, const WireGrid& grid);

      protected:
        void OnRender() override;
        void OnResize() override;
        void OnPropertyChange(const Rml::PropertyIdSet& changed) override;

      private:
        void draw();

        std::vector<Wire> m_wires;
        WireGrid m_grid;
        Rml::Geometry m_geometry;
        bool m_is_stale{true};
    };
} // namespace star::ui
