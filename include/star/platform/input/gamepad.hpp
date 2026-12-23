#pragma once

#include "star/core/types.hpp"

namespace star::platform {
    enum class GamepadButton : u8 {
        South,
        East,
        West,
        North,
        LeftShoulder,
        RightShoulder,
        LeftTrigger,
        RightTrigger,
        LeftStick,
        RightStick,
        Start,
        Back,
        Up,
        Down,
        Left,
        Right,
        LeftStickUp,
        LeftStickDown,
        LeftStickLeft,
        LeftStickRight,
        RightStickUp,
        RightStickDown,
        RightStickLeft,
        RightStickRight,
        Count
    };

    enum class GamepadStyle : u8 {
        Xbox,
        PlayStation,
        Nintendo
    };
} // namespace star::platform
