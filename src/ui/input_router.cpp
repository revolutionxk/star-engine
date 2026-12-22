#include "input_router.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>

#include "star/platform/window.hpp"
#include "star/ui/canvas.hpp"
#include "ui_keys.hpp"
#include "ui_system.hpp"

namespace star::ui {
    constexpr i32 INPUT_PRIORITY = 100;

    InputRouter::InputRouter(platform::Input& input, platform::Window& window, UiSystem& system,
                             const std::vector<std::unique_ptr<Canvas>>& canvases)
        : m_input(input), m_window(window), m_system(system), m_canvases(canvases) {
        m_key_listener = input.add_key_listener([this](const auto& event) { return on_key(event); }, INPUT_PRIORITY);
        m_text_listener = input.add_text_listener([this](const auto& event) { return on_text(event); }, INPUT_PRIORITY);
        m_mouse_button_listener = input.add_mouse_button_listener(
            [this](const auto& event) { return on_mouse_button(event); }, INPUT_PRIORITY);
        m_mouse_move_listener = input.add_mouse_move_listener([this](const auto& event) { on_mouse_move(event); });
        m_scroll_listener =
            input.add_scroll_listener([this](const auto& event) { return on_scroll(event); }, INPUT_PRIORITY);
    }

    InputRouter::~InputRouter() {
        m_input.remove_key_listener(m_key_listener);
        m_input.remove_text_listener(m_text_listener);
        m_input.remove_mouse_button_listener(m_mouse_button_listener);
        m_input.remove_mouse_move_listener(m_mouse_move_listener);
        m_input.remove_scroll_listener(m_scroll_listener);
    }

    void InputRouter::forget(const Canvas& canvas) noexcept {
        if (m_pressed_on == &canvas)
            m_pressed_on = nullptr;
    }

    std::vector<Canvas*> InputRouter::listening() const {
        std::vector<Canvas*> listening;
        for (const auto& canvas : m_canvases | std::views::reverse)
            if (&canvas->window() == &m_window && canvas->accepts_input() && !canvas->is_empty())
                listening.push_back(canvas.get());
        return listening;
    }

    bool InputRouter::is_using_mouse() const {
        return std::ranges::any_of(listening(),
                                   [](const auto* canvas) { return canvas->context().IsMouseInteracting(); });
    }

    bool InputRouter::is_using_keyboard() const {
        return std::ranges::any_of(listening(), [](const auto* canvas) {
            const auto* focused = canvas->context().GetFocusElement();
            return focused && (focused->GetTagName() == "input" || focused->GetTagName() == "textarea");
        });
    }

    int InputRouter::modifiers() const {
        using platform::KeyCode;
        const auto held = [this](const KeyCode left, const KeyCode right) {
            return m_input.is_key_pressed(left) || m_input.is_key_pressed(right);
        };
        int state = 0;
        if (held(KeyCode::LeftShift, KeyCode::RightShift))
            state |= Rml::Input::KM_SHIFT;
        if (held(KeyCode::LeftControl, KeyCode::RightControl))
            state |= Rml::Input::KM_CTRL;
        if (held(KeyCode::LeftAlt, KeyCode::RightAlt))
            state |= Rml::Input::KM_ALT;
        return state;
    }

    bool InputRouter::on_key(const platform::KeyEvent& event) const {
        int state = modifiers();
        if (event.command_pressed)
            state |= Rml::Input::KM_CTRL;

        const auto key = rml_key(event.key);
        for (auto* canvas : listening()) {
            auto& context = canvas->context();
            bool passed = event.action == platform::InputAction::Release ? context.ProcessKeyUp(key, state)
                                                                         : context.ProcessKeyDown(key, state);
            if (event.key == platform::KeyCode::Enter && event.action != platform::InputAction::Release)
                passed &= context.ProcessTextInput('\n');
            if (!passed)
                return true;
        }
        return is_using_keyboard() && !event.command_pressed;
    }

    bool InputRouter::on_text(const platform::TextEvent& event) const {
        for (auto* canvas : listening())
            if (!canvas->context().ProcessTextInput(event.text))
                return true;
        return false;
    }

    bool InputRouter::on_mouse_button(const platform::MouseButtonEvent& event) {
        const int button = rml_button(event.button);
        if (event.action == platform::InputAction::Release) {
            auto* canvas = std::exchange(m_pressed_on, nullptr);
            return canvas && !canvas->context().ProcessMouseButtonUp(button, modifiers());
        }

        for (auto* canvas : listening()) {
            if (!canvas->context().ProcessMouseButtonDown(button, modifiers())) {
                m_pressed_on = canvas;
                return true;
            }
            canvas->context().ProcessMouseButtonUp(button, modifiers());
        }
        return false;
    }

    void InputRouter::on_mouse_move(const platform::MouseMoveEvent& event) const {
        m_system.use(m_window);
        const auto mouse = event.position * m_window.pixel_density();
        for (auto* canvas : listening()) {
            if (!canvas->sides().empty())
                m_system.use(canvas->screen_at(mouse));
            const auto local = mouse - canvas->position();
            canvas->context().ProcessMouseMove(static_cast<int>(local.x), static_cast<int>(local.y), modifiers());
        }
    }

    bool InputRouter::on_scroll(const platform::MouseScrollEvent& event) const {
        for (auto* canvas : listening()) {
            if (canvas->context().IsMouseInteracting()) {
                canvas->context().ProcessMouseWheel({-event.offset.x, -event.offset.y}, modifiers());
                return true;
            }
        }
        return false;
    }
} // namespace star::ui
