#pragma once

#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace Rml {
    class Element;
} // namespace Rml

namespace star::ui {
    struct Wire {
        enum class Shape : u8 {
            Curve,
            Arrow,
        };

        Vector2 from;
        Vector2 to;
        f32 width{2.0f};
        f32 glow{0.0f};
        bool is_picked{false};
        Shape shape{Shape::Curve};

        bool operator==(const Wire&) const = default;
    };

    struct WireGrid {
        Vector2 origin;
        f32 step{0.0f};

        bool operator==(const WireGrid&) const = default;
    };

    void show_wires(Rml::Element& element, std::vector<Wire> wires, const WireGrid& grid = {});
} // namespace star::ui
