#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "star/platform/input/gamepad.hpp"
#include "star/platform/input/input.hpp"

namespace star::platform {
    struct InputBinding {
        enum class Device : u8 {
            Keyboard,
            Mouse,
            Gamepad
        };

        Device device{Device::Keyboard};
        u16 code{0};

        [[nodiscard]] static InputBinding to(const KeyCode key) noexcept {
            return {Device::Keyboard, static_cast<u16>(key)};
        }

        [[nodiscard]] static InputBinding to(const MouseButton button) noexcept {
            return {Device::Mouse, static_cast<u16>(button)};
        }

        [[nodiscard]] static InputBinding to(const GamepadButton button) noexcept {
            return {Device::Gamepad, static_cast<u16>(button)};
        }

        [[nodiscard]] bool operator==(const InputBinding&) const = default;
    };

    [[nodiscard]] std::string to_text(const InputBinding& binding);
    [[nodiscard]] std::optional<InputBinding> binding_from(std::string_view text);
    [[nodiscard]] std::string name_of(const InputBinding& binding, GamepadStyle style = GamepadStyle::Xbox);

    [[nodiscard]] f32 value_of(const InputBinding& binding, const Input& input);
    [[nodiscard]] bool is_just_pressed(const InputBinding& binding, const Input& input);
    [[nodiscard]] bool is_just_released(const InputBinding& binding, const Input& input);
    [[nodiscard]] std::optional<InputBinding> find_just_pressed(const Input& input);
} // namespace star::platform
