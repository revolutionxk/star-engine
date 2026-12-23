#include "star/project/game_settings.hpp"

#include <nlohmann/json.hpp>

namespace star::project {
    void write_settings(const GameSettings& settings, nlohmann::json& document) {
        document["physics_rate"] = settings.physics_rate;
        document["collision_layers"] = settings.collision_layers.write();
        document["input_actions"] = write_actions(settings.input_actions);
    }

    GameSettings read_settings(const nlohmann::json& document) {
        GameSettings settings;
        if (const auto rate = document.find("physics_rate"); rate != document.end() && rate->is_number_unsigned())
            settings.physics_rate = physics::usable_step_rate(rate->get<u32>());
        if (const auto layers = document.find("collision_layers"); layers != document.end())
            settings.collision_layers = physics::CollisionLayers::read(*layers);
        if (const auto actions = document.find("input_actions"); actions != document.end())
            settings.input_actions = platform::read_actions(*actions);
        return settings;
    }
} // namespace star::project
