#include "sdl_input.hpp"

#include <algorithm>

#include "star/core/logger.hpp"
#include "star/core/platform.hpp"

namespace star::platform::sdl {
#ifdef STAR_PLATFORM_MOBILE
    constexpr bool STARTS_WITH_TOUCH = true;
#else
    constexpr bool STARTS_WITH_TOUCH = false;
#endif

    SDLInput::SDLInput() : m_was_touch_used_last(STARTS_WITH_TOUCH) {
        STAR_LOG_INFO(LogCategory::Platform, "SDL Input Manager initialized");
    }

    SDLInput::~SDLInput() {
        STAR_LOG_INFO(LogCategory::Platform, "SDL Input Manager destroyed");
    }

    bool SDLInput::is_key_pressed(const KeyCode key) const {
        return m_pressed_keys.contains(key);
    }

    bool SDLInput::is_key_just_pressed(const KeyCode key) const {
        return m_just_pressed_keys.contains(key);
    }

    bool SDLInput::is_key_just_released(const KeyCode key) const {
        return m_just_released_keys.contains(key);
    }

    bool SDLInput::is_mouse_button_pressed(const MouseButton button) const {
        return m_pressed_mouse_buttons.contains(button);
    }

    bool SDLInput::is_mouse_button_just_pressed(const MouseButton button) const {
        return m_just_pressed_mouse_buttons.contains(button);
    }

    bool SDLInput::is_mouse_button_just_released(const MouseButton button) const {
        return m_just_released_mouse_buttons.contains(button);
    }

    Vector2 SDLInput::mouse_position() const {
        return m_mouse_position;
    }

    Vector2 SDLInput::mouse_delta() const {
        return m_mouse_moved;
    }

    const std::vector<Touch>& SDLInput::touches() const {
        return m_touches;
    }

    bool SDLInput::was_touch_used_last() const {
        return m_was_touch_used_last && !m_gamepads.was_used_last();
    }

    f32 SDLInput::gamepad_value(const GamepadButton button) const {
        return m_gamepads.value(button);
    }

    bool SDLInput::is_gamepad_button_just_pressed(const GamepadButton button) const {
        return m_gamepads.is_just_pressed(button);
    }

    bool SDLInput::is_gamepad_button_just_released(const GamepadButton button) const {
        return m_gamepads.is_just_released(button);
    }

    bool SDLInput::has_gamepad() const {
        return m_gamepads.has_any();
    }

    bool SDLInput::was_gamepad_used_last() const {
        return m_gamepads.was_used_last();
    }

    GamepadStyle SDLInput::gamepad_style() const {
        return m_gamepads.style();
    }

    void SDLInput::rumble(const f32 low, const f32 high, const f32 seconds) {
        m_gamepads.rumble(low, high, seconds);
    }

    SDLInput::InputListenerHandle SDLInput::add_key_listener(KeyEventHandler handler, const i32 priority) {
        return m_key_dispatcher.add(std::move(handler), priority);
    }

    void SDLInput::remove_key_listener(const InputListenerHandle handle) {
        m_key_dispatcher.remove(handle);
    }

    SDLInput::InputListenerHandle SDLInput::add_mouse_button_listener(MouseButtonEventHandler handler,
                                                                      const i32 priority) {
        return m_mouse_button_dispatcher.add(std::move(handler), priority);
    }

    void SDLInput::remove_mouse_button_listener(const InputListenerHandle handle) {
        m_mouse_button_dispatcher.remove(handle);
    }

    SDLInput::InputListenerHandle SDLInput::add_mouse_move_listener(MouseMoveEventHandler handler) {
        return m_mouse_move_dispatcher.add(std::move(handler));
    }

    void SDLInput::remove_mouse_move_listener(const InputListenerHandle handle) {
        m_mouse_move_dispatcher.remove(handle);
    }

    SDLInput::InputListenerHandle SDLInput::add_scroll_listener(MouseScrollEventHandler handler, const i32 priority) {
        return m_scroll_dispatcher.add(std::move(handler), priority);
    }

    void SDLInput::remove_scroll_listener(const InputListenerHandle handle) {
        m_scroll_dispatcher.remove(handle);
    }

    SDLInput::InputListenerHandle SDLInput::add_text_listener(TextEventHandler handler, const i32 priority) {
        return m_text_dispatcher.add(std::move(handler), priority);
    }

    void SDLInput::remove_text_listener(const InputListenerHandle handle) {
        m_text_dispatcher.remove(handle);
    }

    void SDLInput::begin_frame() {
        m_just_pressed_keys.clear();
        m_just_released_keys.clear();
        m_just_pressed_mouse_buttons.clear();
        m_just_released_mouse_buttons.clear();

        std::erase_if(m_touches, [](const Touch& touch) { return touch.has_ended; });
        for (auto& touch : m_touches) {
            touch.has_begun = false;
            touch.moved = {};
        }

        m_held.begin_frame();
        m_gamepads.begin_frame();
        m_mouse_moved = {};
    }

    KeyEvent SDLInput::key_event(const SDL_KeyboardEvent& event, const KeyCode key, const InputAction action) {
#ifdef STAR_PLATFORM_MACOS
        constexpr SDL_Keymod command = SDL_KMOD_GUI;
#else
        constexpr SDL_Keymod command = SDL_KMOD_CTRL;
#endif
        return {
            .key = key,
            .action = action,
            .ctrl_pressed = (event.mod & SDL_KMOD_CTRL) != 0,
            .alt_pressed = (event.mod & SDL_KMOD_ALT) != 0,
            .shift_pressed = (event.mod & SDL_KMOD_SHIFT) != 0,
            .command_pressed = (event.mod & command) != 0,
        };
    }

    void SDLInput::follow_finger(const SDL_TouchFingerEvent& event) {
        const auto device = SDL_GetTouchDeviceType(event.touchID);
        if (device == SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE || device == SDL_TOUCH_DEVICE_INDIRECT_RELATIVE)
            return;
        int width = 0;
        int height = 0;
        SDL_GetWindowSize(SDL_GetWindowFromID(event.windowID), &width, &height);
        const Vector2 position{event.x * static_cast<f32>(width), event.y * static_cast<f32>(height)};
        m_was_touch_used_last = true;

        const auto is_same = [&event](const Touch& touch) {
            return touch.finger == event.fingerID && !touch.has_ended;
        };
        auto touch = std::ranges::find_if(m_touches, is_same);
        if (event.type == SDL_EVENT_FINGER_DOWN && touch == m_touches.end()) {
            m_touches.push_back({.finger = event.fingerID, .position = position, .has_begun = true});
            touch = m_touches.end() - 1;
        }
        if (touch == m_touches.end())
            return;
        touch->moved = touch->moved + (position - touch->position);
        touch->position = position;
        touch->pressure = event.pressure;
        touch->has_ended = event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_FINGER_CANCELED;
    }

    static bool is_from_keyboard_or_mouse(const SDL_Event& event) {
        return event.type == SDL_EVENT_KEY_DOWN ||
               (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.which != SDL_TOUCH_MOUSEID) ||
               (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.which != SDL_TOUCH_MOUSEID &&
                (event.motion.xrel != 0.0f || event.motion.yrel != 0.0f));
    }

    void SDLInput::process_event(const SDL_Event& event) {
        m_gamepads.process_event(event);
        if (is_from_keyboard_or_mouse(event))
            m_was_touch_used_last = false;
        switch (event.type) {
            case SDL_EVENT_KEY_DOWN: {
                const KeyCode key = sdl_keycode_to_keycode(event.key.key);
                if (key == KeyCode::Unknown)
                    break;
                const bool is_new = m_pressed_keys.insert(key).second;
                if (is_new)
                    m_just_pressed_keys.insert(key);
                m_key_dispatcher.dispatch(key_event(event.key, key, is_new ? InputAction::Press : InputAction::Repeat));
                break;
            }

            case SDL_EVENT_KEY_UP: {
                const KeyCode key = sdl_keycode_to_keycode(event.key.key);
                if (m_pressed_keys.erase(key) == 0)
                    break;
                m_just_released_keys.insert(key);
                m_key_dispatcher.dispatch(key_event(event.key, key, InputAction::Release));
                break;
            }

            case SDL_EVENT_TEXT_INPUT:
                m_text_dispatcher.dispatch({event.text.text});
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                if (const MouseButton button = sdl_button_to_mouse_button(event.button.button);
                    button != MouseButton::Unknown) {
                    if (!m_pressed_mouse_buttons.contains(button)) {
                        m_pressed_mouse_buttons.insert(button);
                        m_just_pressed_mouse_buttons.insert(button);

                        MouseButtonEvent mouse_event{};
                        mouse_event.button = button;
                        mouse_event.action = InputAction::Press;
                        mouse_event.position = {static_cast<f32>(event.button.x), static_cast<f32>(event.button.y)};
                        const bool is_taken = m_mouse_button_dispatcher.dispatch(mouse_event);
                        if (is_taken && event.button.which == SDL_TOUCH_MOUSEID) {
                            m_pressed_mouse_buttons.erase(button);
                            m_just_pressed_mouse_buttons.erase(button);
                            m_taken_mouse_buttons.insert(button);
                        }
                    }
                }
                break;
            }

            case SDL_EVENT_MOUSE_BUTTON_UP: {
                if (const MouseButton button = sdl_button_to_mouse_button(event.button.button);
                    button != MouseButton::Unknown) {
                    const bool was_pressed = m_pressed_mouse_buttons.erase(button) > 0;
                    if (was_pressed || m_taken_mouse_buttons.erase(button) > 0) {
                        if (was_pressed)
                            m_just_released_mouse_buttons.insert(button);

                        MouseButtonEvent mouse_event{};
                        mouse_event.button = button;
                        mouse_event.action = InputAction::Release;
                        mouse_event.position = {static_cast<f32>(event.button.x), static_cast<f32>(event.button.y)};
                        m_mouse_button_dispatcher.dispatch(mouse_event);
                    }
                }
                break;
            }

            case SDL_EVENT_MOUSE_MOTION: {
                m_mouse_position = {static_cast<f32>(event.motion.x), static_cast<f32>(event.motion.y)};
                m_mouse_moved = m_mouse_moved + Vector2{event.motion.xrel, event.motion.yrel};

                MouseMoveEvent move_event{};
                move_event.position = m_mouse_position;
                move_event.delta = {static_cast<f32>(event.motion.xrel), static_cast<f32>(event.motion.yrel)};
                m_mouse_move_dispatcher.dispatch(move_event);
                break;
            }

            case SDL_EVENT_FINGER_DOWN:
            case SDL_EVENT_FINGER_MOTION:
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                follow_finger(event.tfinger);
                break;

            case SDL_EVENT_MOUSE_WHEEL: {
                MouseScrollEvent scroll_event{};
                scroll_event.offset = {static_cast<f32>(event.wheel.x), static_cast<f32>(event.wheel.y)};
                scroll_event.position = m_mouse_position;
                m_scroll_dispatcher.dispatch(scroll_event);
                break;
            }

            default:
                break;
        }
    }

    KeyCode SDLInput::sdl_keycode_to_keycode(const SDL_Keycode sdl_key) {
        switch (sdl_key) {
            case SDLK_A:
                return KeyCode::A;
            case SDLK_B:
                return KeyCode::B;
            case SDLK_C:
                return KeyCode::C;
            case SDLK_D:
                return KeyCode::D;
            case SDLK_E:
                return KeyCode::E;
            case SDLK_F:
                return KeyCode::F;
            case SDLK_G:
                return KeyCode::G;
            case SDLK_H:
                return KeyCode::H;
            case SDLK_I:
                return KeyCode::I;
            case SDLK_J:
                return KeyCode::J;
            case SDLK_K:
                return KeyCode::K;
            case SDLK_L:
                return KeyCode::L;
            case SDLK_M:
                return KeyCode::M;
            case SDLK_N:
                return KeyCode::N;
            case SDLK_O:
                return KeyCode::O;
            case SDLK_P:
                return KeyCode::P;
            case SDLK_Q:
                return KeyCode::Q;
            case SDLK_R:
                return KeyCode::R;
            case SDLK_S:
                return KeyCode::S;
            case SDLK_T:
                return KeyCode::T;
            case SDLK_U:
                return KeyCode::U;
            case SDLK_V:
                return KeyCode::V;
            case SDLK_W:
                return KeyCode::W;
            case SDLK_X:
                return KeyCode::X;
            case SDLK_Y:
                return KeyCode::Y;
            case SDLK_Z:
                return KeyCode::Z;
            case SDLK_0:
                return KeyCode::Key0;
            case SDLK_1:
                return KeyCode::Key1;
            case SDLK_2:
                return KeyCode::Key2;
            case SDLK_3:
                return KeyCode::Key3;
            case SDLK_4:
                return KeyCode::Key4;
            case SDLK_5:
                return KeyCode::Key5;
            case SDLK_6:
                return KeyCode::Key6;
            case SDLK_7:
                return KeyCode::Key7;
            case SDLK_8:
                return KeyCode::Key8;
            case SDLK_9:
                return KeyCode::Key9;
            case SDLK_F1:
                return KeyCode::F1;
            case SDLK_F2:
                return KeyCode::F2;
            case SDLK_F3:
                return KeyCode::F3;
            case SDLK_F4:
                return KeyCode::F4;
            case SDLK_F5:
                return KeyCode::F5;
            case SDLK_F6:
                return KeyCode::F6;
            case SDLK_F7:
                return KeyCode::F7;
            case SDLK_F8:
                return KeyCode::F8;
            case SDLK_F9:
                return KeyCode::F9;
            case SDLK_F10:
                return KeyCode::F10;
            case SDLK_F11:
                return KeyCode::F11;
            case SDLK_F12:
                return KeyCode::F12;
            case SDLK_UP:
                return KeyCode::Up;
            case SDLK_DOWN:
                return KeyCode::Down;
            case SDLK_LEFT:
                return KeyCode::Left;
            case SDLK_RIGHT:
                return KeyCode::Right;
            case SDLK_COMMA:
                return KeyCode::Comma;
            case SDLK_SPACE:
                return KeyCode::Space;
            case SDLK_RETURN:
                return KeyCode::Enter;
            case SDLK_TAB:
                return KeyCode::Tab;
            case SDLK_ESCAPE:
                return KeyCode::Escape;
            case SDLK_BACKSPACE:
                return KeyCode::Backspace;
            case SDLK_DELETE:
                return KeyCode::Delete;
            case SDLK_LSHIFT:
                return KeyCode::LeftShift;
            case SDLK_RSHIFT:
                return KeyCode::RightShift;
            case SDLK_LCTRL:
                return KeyCode::LeftControl;
            case SDLK_RCTRL:
                return KeyCode::RightControl;
            case SDLK_LALT:
                return KeyCode::LeftAlt;
            case SDLK_RALT:
                return KeyCode::RightAlt;
            case SDLK_CAPSLOCK:
                return KeyCode::CapsLock;
            case SDLK_NUMLOCKCLEAR:
                return KeyCode::NumLock;
            case SDLK_SCROLLLOCK:
                return KeyCode::ScrollLock;
            case SDLK_INSERT:
                return KeyCode::Insert;
            case SDLK_HOME:
                return KeyCode::Home;
            case SDLK_END:
                return KeyCode::End;
            case SDLK_PAGEUP:
                return KeyCode::PageUp;
            case SDLK_PAGEDOWN:
                return KeyCode::PageDown;

            default:
                return KeyCode::Unknown;
        }
    }

    MouseButton SDLInput::sdl_button_to_mouse_button(const u8 sdl_button) {
        switch (sdl_button) {
            case SDL_BUTTON_LEFT:
                return MouseButton::Left;
            case SDL_BUTTON_MIDDLE:
                return MouseButton::Middle;
            case SDL_BUTTON_RIGHT:
                return MouseButton::Right;
            case SDL_BUTTON_X1:
                return MouseButton::X1;
            case SDL_BUTTON_X2:
                return MouseButton::X2;
            default:
                return MouseButton::Unknown;
        }
    }

} // namespace star::platform::sdl
