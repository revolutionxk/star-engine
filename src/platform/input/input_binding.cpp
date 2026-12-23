#include "star/platform/input/input_binding.hpp"

#include <array>
#include <utility>

#include "star/platform/input/key_names.hpp"

namespace star::platform {
    constexpr std::string_view KEYBOARD = "Key.";
    constexpr std::string_view MOUSE = "Mouse.";
    constexpr std::string_view GAMEPAD = "Pad.";

    constexpr std::array<std::string_view, static_cast<std::size_t>(MouseButton::Unknown)> MOUSE_BUTTONS{
        "Left", "Middle", "Right", "X1", "X2"};

    constexpr std::array<std::string_view, static_cast<std::size_t>(GamepadButton::Count)> GAMEPAD_BUTTONS{
        "South",        "East",           "West",           "North",
        "LeftShoulder", "RightShoulder",  "LeftTrigger",    "RightTrigger",
        "LeftStick",    "RightStick",     "Start",          "Back",
        "Up",           "Down",           "Left",           "Right",
        "LeftStickUp",  "LeftStickDown",  "LeftStickLeft",  "LeftStickRight",
        "RightStickUp", "RightStickDown", "RightStickLeft", "RightStickRight"};

    using PrintedNames = std::array<std::string_view, static_cast<std::size_t>(GamepadButton::Back) + 1>;

    constexpr PrintedNames ON_XBOX{"A",  "B",  "X",          "Y",           "LB",   "RB",
                                   "LT", "RT", "Left stick", "Right stick", "Menu", "View"};
    constexpr PrintedNames ON_PLAYSTATION{"Cross", "Circle", "Square", "Triangle", "L1",      "R1",
                                          "L2",    "R2",     "L3",     "R3",       "Options", "Create"};
    constexpr PrintedNames ON_NINTENDO{"B", "A", "Y", "X", "L", "R", "ZL", "ZR", "Left stick", "Right stick", "+", "-"};

    constexpr std::array<std::string_view, 12> DIRECTIONS{"D-pad up",         "D-pad down",       "D-pad left",
                                                          "D-pad right",      "Left stick up",    "Left stick down",
                                                          "Left stick left",  "Left stick right", "Right stick up",
                                                          "Right stick down", "Right stick left", "Right stick right"};

    template<std::size_t N>
    static std::optional<u16> find_name(const std::array<std::string_view, N>& names, const std::string_view name) {
        const auto it = std::ranges::find(names, name);
        return it != names.end() ? std::optional{static_cast<u16>(it - names.begin())} : std::nullopt;
    }

    std::string to_text(const InputBinding& binding) {
        switch (binding.device) {
            case InputBinding::Device::Keyboard:
                return std::string{KEYBOARD} + name_of(static_cast<KeyCode>(binding.code));
            case InputBinding::Device::Mouse:
                return binding.code < MOUSE_BUTTONS.size() ? std::string{MOUSE}.append(MOUSE_BUTTONS[binding.code])
                                                           : std::string{};
            case InputBinding::Device::Gamepad:
                return binding.code < GAMEPAD_BUTTONS.size()
                           ? std::string{GAMEPAD}.append(GAMEPAD_BUTTONS[binding.code])
                           : std::string{};
        }
        return {};
    }

    std::optional<InputBinding> binding_from(std::string_view text) {
        const auto starts_with = [&text](const std::string_view device) {
            if (!text.starts_with(device))
                return false;
            text.remove_prefix(device.size());
            return true;
        };
        if (starts_with(KEYBOARD)) {
            const auto key = key_named(text);
            return key != KeyCode::Unknown ? std::optional{InputBinding::to(key)} : std::nullopt;
        }
        if (starts_with(MOUSE))
            if (const auto button = find_name(MOUSE_BUTTONS, text))
                return InputBinding{InputBinding::Device::Mouse, *button};
        if (starts_with(GAMEPAD))
            if (const auto button = find_name(GAMEPAD_BUTTONS, text))
                return InputBinding{InputBinding::Device::Gamepad, *button};
        return std::nullopt;
    }

    std::string name_of(const InputBinding& binding, const GamepadStyle style) {
        switch (binding.device) {
            case InputBinding::Device::Keyboard:
                return name_of(static_cast<KeyCode>(binding.code));
            case InputBinding::Device::Mouse:
                return binding.code < MOUSE_BUTTONS.size() ? std::string{MOUSE_BUTTONS[binding.code]} + " mouse"
                                                           : std::string{};
            case InputBinding::Device::Gamepad: {
                const auto& printed = style == GamepadStyle::PlayStation ? ON_PLAYSTATION
                                      : style == GamepadStyle::Nintendo  ? ON_NINTENDO
                                                                         : ON_XBOX;
                if (binding.code < printed.size())
                    return std::string{printed[binding.code]};
                const auto direction = binding.code - printed.size();
                return direction < DIRECTIONS.size() ? std::string{DIRECTIONS[direction]} : std::string{};
            }
        }
        return {};
    }

    f32 value_of(const InputBinding& binding, const Input& input) {
        switch (binding.device) {
            case InputBinding::Device::Keyboard:
                return input.is_key_pressed(static_cast<KeyCode>(binding.code)) ? 1.0f : 0.0f;
            case InputBinding::Device::Mouse:
                return input.is_mouse_button_pressed(static_cast<MouseButton>(binding.code)) ? 1.0f : 0.0f;
            case InputBinding::Device::Gamepad:
                return input.gamepad_value(static_cast<GamepadButton>(binding.code));
        }
        return 0.0f;
    }

    bool is_just_pressed(const InputBinding& binding, const Input& input) {
        switch (binding.device) {
            case InputBinding::Device::Keyboard:
                return input.is_key_just_pressed(static_cast<KeyCode>(binding.code));
            case InputBinding::Device::Mouse:
                return input.is_mouse_button_just_pressed(static_cast<MouseButton>(binding.code));
            case InputBinding::Device::Gamepad:
                return input.is_gamepad_button_just_pressed(static_cast<GamepadButton>(binding.code));
        }
        return false;
    }

    bool is_just_released(const InputBinding& binding, const Input& input) {
        switch (binding.device) {
            case InputBinding::Device::Keyboard:
                return input.is_key_just_released(static_cast<KeyCode>(binding.code));
            case InputBinding::Device::Mouse:
                return input.is_mouse_button_just_released(static_cast<MouseButton>(binding.code));
            case InputBinding::Device::Gamepad:
                return input.is_gamepad_button_just_released(static_cast<GamepadButton>(binding.code));
        }
        return false;
    }

    std::optional<InputBinding> find_just_pressed(const Input& input) {
        for (const auto key : all_keys())
            if (input.is_key_just_pressed(key))
                return InputBinding::to(key);
        for (u8 button = 0; button < static_cast<u8>(MouseButton::Unknown); ++button)
            if (input.is_mouse_button_just_pressed(static_cast<MouseButton>(button)))
                return InputBinding::to(static_cast<MouseButton>(button));
        for (u8 button = 0; button < static_cast<u8>(GamepadButton::Count); ++button)
            if (input.is_gamepad_button_just_pressed(static_cast<GamepadButton>(button)))
                return InputBinding::to(static_cast<GamepadButton>(button));
        return std::nullopt;
    }
} // namespace star::platform
