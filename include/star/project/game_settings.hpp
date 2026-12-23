#pragma once

#include <nlohmann/json_fwd.hpp>

#include "star/physics/collision_layers.hpp"
#include "star/physics/step_rate.hpp"

namespace star::project {
    struct GameSettings {
        u32 physics_rate{physics::DEFAULT_STEP_RATE};
        physics::CollisionLayers collision_layers;
    };

    void write_settings(const GameSettings& settings, nlohmann::json& document);
    [[nodiscard]] GameSettings read_settings(const nlohmann::json& document);
} // namespace star::project
