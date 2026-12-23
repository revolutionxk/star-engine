#pragma once

#include <vector>

#include <RmlUi/Core/Element.h>

#include "star/math/math.hpp"

namespace star::ui {
    void show_plot(Rml::Element& plot, std::vector<Vector2> points);
} // namespace star::ui
