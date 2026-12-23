#pragma once

#include <array>
#include <bitset>
#include <unordered_map>

#include "SDL3/SDL.h"
#include "star/platform/input/gamepad.hpp"

namespace star::platform::sdl {
    class SDLGamepads {
      public:
        SDLGamepads() = default;
        ~SDLGamepads();

        SDLGamepads(const SDLGamepads&) = delete;
        SDLGamepads& operator=(const SDLGamepads&) = delete;

        void begin_frame();
        void process_event(const SDL_Event& event);
        void rumble(f32 low, f32 high, f32 seconds) const;

        [[nodiscard]] f32 value(GamepadButton button) const;

        [[nodiscard]] bool is_just_pressed(const GamepadButton button) const {
            return m_just_pressed.test(static_cast<std::size_t>(button));
        }

        [[nodiscard]] bool is_just_released(const GamepadButton button) const {
            return m_just_released.test(static_cast<std::size_t>(button));
        }

        [[nodiscard]] bool has_any() const noexcept {
            return !m_opened.empty();
        }

        [[nodiscard]] bool was_used_last() const noexcept {
            return m_was_used_last;
        }

        [[nodiscard]] GamepadStyle style() const;

      private:
        static constexpr std::size_t BUTTONS = static_cast<std::size_t>(GamepadButton::Count);

        void press(GamepadButton button, bool is_pressed);
        void press_by_value(GamepadButton button);
        void move_axis(SDL_GamepadAxis axis, f32 value);
        void release_all();

        std::unordered_map<SDL_JoystickID, SDL_Gamepad*> m_opened;
        std::array<f32, SDL_GAMEPAD_AXIS_COUNT> m_axes{};
        std::bitset<BUTTONS> m_pressed;
        std::bitset<BUTTONS> m_just_pressed;
        std::bitset<BUTTONS> m_just_released;
        SDL_JoystickID m_last{0};
        bool m_was_used_last{false};
    };
} // namespace star::platform::sdl
