#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "star/platform/input/input_binding.hpp"

namespace star::platform {
    struct GameAction {
        std::string name;
        std::vector<InputBinding> bindings;

        [[nodiscard]] f32 value(const Input& input) const;
        [[nodiscard]] bool is_down(const Input& input) const;
        [[nodiscard]] bool is_just_pressed(const Input& input) const;
        [[nodiscard]] bool is_just_released(const Input& input) const;

        [[nodiscard]] bool operator==(const GameAction&) const = default;
    };

    using GameActions = std::vector<GameAction>;

    [[nodiscard]] GameActions standard_actions();
    [[nodiscard]] const GameAction* find_action(const GameActions& actions, std::string_view name);
    [[nodiscard]] GameAction* find_action(GameActions& actions, std::string_view name);

    [[nodiscard]] nlohmann::json write_actions(const GameActions& actions);
    [[nodiscard]] GameActions read_actions(const nlohmann::json& document);
} // namespace star::platform
