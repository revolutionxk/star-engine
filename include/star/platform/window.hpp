#pragma once
#include <functional>

#include "platform_data.hpp"
#include "star/core/common.hpp"
#include "window_config.hpp"

namespace star::platform {
    class Input;

    enum class Cursor : u8 {
        Arrow,
        Text,
        Pointer,
        Move,
        ResizeHorizontal,
        ResizeVertical,
        Cross,
        Unavailable,
        Count
    };

    class Window {
      public:
        virtual ~Window() = default;

        virtual bool create(const WindowConfiguration& config);
        virtual void destroy() = 0;
        virtual void poll_events() = 0;

        [[nodiscard]] bool is_open() const noexcept {
            return m_open;
        }

        void close() noexcept {
            m_open = false;
        }

        virtual void* handle() const = 0;
        virtual void* native_handle() const = 0;

        virtual void* display_handle() const {
            return nullptr;
        }

        virtual NativeWindowHandleType native_handle_type() const {
            return NativeWindowHandleType::Default;
        }

        virtual PlatformData platform_data() = 0;

        virtual Vector2 size() const = 0;

        virtual f32 pixel_density() const {
            return 1.0f;
        }

        virtual void show() = 0;
        virtual void hide() = 0;
        virtual void focus() = 0;
        [[nodiscard]] virtual bool is_focused() const = 0;

        virtual void set_title(const std::string& title) const = 0;
        virtual void set_size(int width, int height) = 0;

        virtual void set_input(Input* input) {}

        virtual void set_relative_mouse_mode(bool enabled) {}

        virtual void set_cursor(Cursor cursor) {}

        virtual void start_text_input(const Vector2& caret, f32 line_height) {}

        virtual void stop_text_input() {}

        using ResizeCallback = std::function<void(u32, u32)>;

        virtual void set_resize_callback(ResizeCallback callback) {
            m_resize_callback = std::move(callback);
        }

        static std::unique_ptr<Window> create();

      protected:
        bool m_open = true;
        WindowConfiguration m_configuration{};
        ResizeCallback m_resize_callback;
    };
} // namespace star::platform
