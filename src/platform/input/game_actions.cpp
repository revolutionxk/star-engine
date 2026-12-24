#include "star/platform/input/game_actions.hpp"

#include <algorithm>

#include <nlohmann/json.hpp>

namespace star::platform {
    constexpr f32 HALF_WAY = 0.5f;

    f32 GameAction::value(const Input& input) const {
        f32 most = input.held().now(name);
        for (const auto& binding : bindings)
            most = std::max(most, value_of(binding, input));
        return most;
    }

    bool GameAction::is_down(const Input& input) const {
        return value(input) > HALF_WAY;
    }

    bool GameAction::is_just_pressed(const Input& input) const {
        const auto& held = input.held();
        return (held.now(name) > HALF_WAY && held.before(name) <= HALF_WAY) ||
               std::ranges::any_of(bindings,
                                   [&input](const auto& binding) { return platform::is_just_pressed(binding, input); });
    }

    bool GameAction::is_just_released(const Input& input) const {
        return !is_down(input) &&
               (input.held().before(name) > HALF_WAY || std::ranges::any_of(bindings, [&input](const auto& binding) {
                    return platform::is_just_released(binding, input);
                }));
    }

    GameActions standard_actions() {
        using enum GamepadButton;
        const auto key = [](const KeyCode code) { return InputBinding::to(code); };
        const auto pad = [](const GamepadButton button) { return InputBinding::to(button); };
        const auto mouse = [](const MouseButton button) { return InputBinding::to(button); };
        return {{"Forward", {key(KeyCode::W), key(KeyCode::Up), pad(LeftStickUp)}},
                {"Back", {key(KeyCode::S), key(KeyCode::Down), pad(LeftStickDown)}},
                {"Left", {key(KeyCode::A), key(KeyCode::Left), pad(LeftStickLeft)}},
                {"Right", {key(KeyCode::D), key(KeyCode::Right), pad(LeftStickRight)}},
                {"Jump", {key(KeyCode::Space), pad(South)}},
                {"Run", {key(KeyCode::LeftShift), pad(LeftStick)}},
                {"Crouch", {key(KeyCode::LeftControl), pad(East)}},
                {"Use", {key(KeyCode::E), pad(West)}},
                {"Attack", {mouse(MouseButton::Left), pad(RightTrigger)}},
                {"Aim", {mouse(MouseButton::Right), pad(LeftTrigger)}},
                {"Reload", {key(KeyCode::R), pad(North)}},
                {"Pause", {key(KeyCode::Escape), pad(Start)}}};
    }

    const GameAction* find_action(const GameActions& actions, const std::string_view name) {
        const auto it = std::ranges::find(actions, name, &GameAction::name);
        return it != actions.end() ? &*it : nullptr;
    }

    GameAction* find_action(GameActions& actions, const std::string_view name) {
        const auto it = std::ranges::find(actions, name, &GameAction::name);
        return it != actions.end() ? &*it : nullptr;
    }

    nlohmann::json write_actions(const GameActions& actions) {
        auto document = nlohmann::json::array();
        for (const auto& [name, bindings] : actions) {
            auto texts = nlohmann::json::array();
            for (const auto& binding : bindings)
                texts.push_back(to_text(binding));
            document.push_back({{"name", name}, {"bindings", std::move(texts)}});
        }
        return document;
    }

    GameActions read_actions(const nlohmann::json& document) {
        GameActions actions;
        for (const auto& saved : document) {
            const auto name = saved.is_object() ? saved.find("name") : saved.end();
            if (name == saved.end() || !name->is_string() || find_action(actions, name->get<std::string>()))
                continue;
            auto& action = actions.emplace_back(GameAction{.name = name->get<std::string>(), .bindings = {}});
            if (const auto bindings = saved.find("bindings"); bindings != saved.end())
                for (const auto& text : *bindings)
                    if (const auto binding = text.is_string() ? binding_from(text.get<std::string>()) : std::nullopt)
                        action.bindings.push_back(*binding);
        }
        return actions;
    }
} // namespace star::platform
