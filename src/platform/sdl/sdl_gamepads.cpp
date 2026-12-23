#include "sdl_gamepads.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>

#include "star/core/logger.hpp"

namespace star::platform::sdl {
    constexpr f32 DEAD_ZONE = 0.16f;
    constexpr f32 PRESSED_FROM = 0.5f;
    constexpr f32 RELEASED_UNDER = 0.4f;
    constexpr f32 LARGEST_AXIS = 32767.0f;
    constexpr f32 STRONGEST = 65535.0f;

    static std::optional<GamepadButton> to_button(const u8 button) {
        switch (static_cast<SDL_GamepadButton>(button)) {
            case SDL_GAMEPAD_BUTTON_SOUTH:
                return GamepadButton::South;
            case SDL_GAMEPAD_BUTTON_EAST:
                return GamepadButton::East;
            case SDL_GAMEPAD_BUTTON_WEST:
                return GamepadButton::West;
            case SDL_GAMEPAD_BUTTON_NORTH:
                return GamepadButton::North;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
                return GamepadButton::LeftShoulder;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
                return GamepadButton::RightShoulder;
            case SDL_GAMEPAD_BUTTON_LEFT_STICK:
                return GamepadButton::LeftStick;
            case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
                return GamepadButton::RightStick;
            case SDL_GAMEPAD_BUTTON_START:
                return GamepadButton::Start;
            case SDL_GAMEPAD_BUTTON_BACK:
                return GamepadButton::Back;
            case SDL_GAMEPAD_BUTTON_DPAD_UP:
                return GamepadButton::Up;
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
                return GamepadButton::Down;
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
                return GamepadButton::Left;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
                return GamepadButton::Right;
            default:
                return std::nullopt;
        }
    }

    SDLGamepads::~SDLGamepads() {
        if (SDL_WasInit(SDL_INIT_GAMEPAD))
            for (auto* gamepad : m_opened | std::views::values)
                SDL_CloseGamepad(gamepad);
    }

    void SDLGamepads::begin_frame() {
        m_just_pressed.reset();
        m_just_released.reset();
    }

    void SDLGamepads::process_event(const SDL_Event& event) {
        switch (event.type) {
            case SDL_EVENT_GAMEPAD_ADDED:
                if (m_opened.contains(event.gdevice.which))
                    break;
                if (auto* gamepad = SDL_OpenGamepad(event.gdevice.which)) {
                    m_opened[event.gdevice.which] = gamepad;
                    m_last = event.gdevice.which;
                    STAR_LOG_INFO(LogCategory::Platform, "Gamepad connected: {}", SDL_GetGamepadName(gamepad));
                }
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (const auto gamepad = m_opened.find(event.gdevice.which); gamepad != m_opened.end()) {
                    SDL_CloseGamepad(gamepad->second);
                    m_opened.erase(gamepad);
                    release_all();
                    STAR_LOG_INFO(LogCategory::Platform, "Gamepad disconnected");
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                m_last = event.gbutton.which;
                m_was_used_last = true;
                if (const auto button = to_button(event.gbutton.button))
                    press(*button, event.gbutton.down);
                break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
                const f32 value = std::max(static_cast<f32>(event.gaxis.value) / LARGEST_AXIS, -1.0f);
                if (std::abs(value) > PRESSED_FROM) {
                    m_last = event.gaxis.which;
                    m_was_used_last = true;
                }
                move_axis(static_cast<SDL_GamepadAxis>(event.gaxis.axis), value);
                break;
            }
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_MOTION:
                m_was_used_last = false;
                break;
            default:
                break;
        }
    }

    void SDLGamepads::press(const GamepadButton button, const bool is_pressed) {
        const auto index = static_cast<std::size_t>(button);
        if (m_pressed.test(index) == is_pressed)
            return;
        m_pressed.set(index, is_pressed);
        (is_pressed ? m_just_pressed : m_just_released).set(index);
    }

    void SDLGamepads::press_by_value(const GamepadButton button) {
        const bool was_pressed = m_pressed.test(static_cast<std::size_t>(button));
        press(button, value(button) > (was_pressed ? RELEASED_UNDER : PRESSED_FROM));
    }

    void SDLGamepads::move_axis(const SDL_GamepadAxis axis, const f32 value) {
        using enum GamepadButton;
        if (axis < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT)
            return;
        m_axes[static_cast<std::size_t>(axis)] = value;
        for (const auto button : {LeftTrigger, RightTrigger, LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
                                  RightStickUp, RightStickDown, RightStickLeft, RightStickRight})
            press_by_value(button);
    }

    void SDLGamepads::release_all() {
        m_axes = {};
        for (std::size_t button = 0; button < BUTTONS; ++button)
            press(static_cast<GamepadButton>(button), false);
    }

    f32 SDLGamepads::value(const GamepadButton button) const {
        using enum GamepadButton;
        const auto stick = [this](const SDL_GamepadAxis along, const SDL_GamepadAxis across, const f32 way) {
            const f32 value = m_axes[along];
            const f32 length = std::hypot(value, m_axes[across]);
            if (length <= DEAD_ZONE)
                return 0.0f;
            const f32 reach = std::min((length - DEAD_ZONE) / (1.0f - DEAD_ZONE), 1.0f);
            return std::clamp(value / length * reach * way, 0.0f, 1.0f);
        };
        switch (button) {
            case LeftTrigger:
                return std::max(m_axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER], 0.0f);
            case RightTrigger:
                return std::max(m_axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER], 0.0f);
            case LeftStickUp:
                return stick(SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_LEFTX, -1.0f);
            case LeftStickDown:
                return stick(SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_LEFTX, 1.0f);
            case LeftStickLeft:
                return stick(SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, -1.0f);
            case LeftStickRight:
                return stick(SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, 1.0f);
            case RightStickUp:
                return stick(SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_RIGHTX, -1.0f);
            case RightStickDown:
                return stick(SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_RIGHTX, 1.0f);
            case RightStickLeft:
                return stick(SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, -1.0f);
            case RightStickRight:
                return stick(SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, 1.0f);
            default:
                return button < Count && m_pressed.test(static_cast<std::size_t>(button)) ? 1.0f : 0.0f;
        }
    }

    GamepadStyle SDLGamepads::style() const {
        const auto last = m_opened.find(m_last);
        switch (last != m_opened.end() ? SDL_GetGamepadType(last->second) : SDL_GAMEPAD_TYPE_UNKNOWN) {
            case SDL_GAMEPAD_TYPE_PS3:
            case SDL_GAMEPAD_TYPE_PS4:
            case SDL_GAMEPAD_TYPE_PS5:
                return GamepadStyle::PlayStation;
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
                return GamepadStyle::Nintendo;
            default:
                return GamepadStyle::Xbox;
        }
    }

    void SDLGamepads::rumble(const f32 low, const f32 high, const f32 seconds) const {
        const auto last = m_opened.find(m_last);
        if (last == m_opened.end())
            return;
        const auto strength = [](const f32 share) {
            return static_cast<u16>(std::clamp(share, 0.0f, 1.0f) * STRONGEST);
        };
        SDL_RumbleGamepad(last->second, strength(low), strength(high),
                          static_cast<u32>(std::max(seconds, 0.0f) * 1000.0f));
    }
} // namespace star::platform::sdl
