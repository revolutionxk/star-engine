#pragma once

#include <functional>

#include "properties.hpp"
#include "star/physics/collision_layers.hpp"

namespace star::editor {
    struct LayerEdit {
        std::function<physics::CollisionLayers&()> layers;
        std::function<void()> save;
        std::function<void()> show_again;
    };

    void add_collision_layers(PropertyList& list, const LayerEdit& edit);
} // namespace star::editor
