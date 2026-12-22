#pragma once

#include <memory>
#include <vector>

#include "star/platform/input/input.hpp"

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::ui {
    class Canvas;
    class UiSystem;

    class InputRouter {
      public:
        InputRouter(platform::Input& input, platform::Window& window, UiSystem& system,
                    const std::vector<std::unique_ptr<Canvas>>& canvases);
        ~InputRouter();

        InputRouter(const InputRouter&) = delete;
        InputRouter& operator=(const InputRouter&) = delete;

        void forget(const Canvas& canvas) noexcept;

        [[nodiscard]] bool is_using_mouse() const;
        [[nodiscard]] bool is_using_keyboard() const;

      private:
        bool on_key(const platform::KeyEvent& event) const;
        bool on_text(const platform::TextEvent& event) const;
        bool on_mouse_button(const platform::MouseButtonEvent& event);
        void on_mouse_move(const platform::MouseMoveEvent& event) const;
        bool on_scroll(const platform::MouseScrollEvent& event) const;

        [[nodiscard]] std::vector<Canvas*> listening() const;
        [[nodiscard]] int modifiers() const;

        platform::Input& m_input;
        platform::Window& m_window;
        UiSystem& m_system;
        const std::vector<std::unique_ptr<Canvas>>& m_canvases;
        Canvas* m_pressed_on{nullptr};

        EventListenerHandle m_key_listener;
        EventListenerHandle m_text_listener;
        EventListenerHandle m_mouse_button_listener;
        EventListenerHandle m_mouse_move_listener;
        EventListenerHandle m_scroll_listener;
    };
} // namespace star::ui
