#pragma once
#include <filesystem>
#include <functional>

#include "insets.hpp"
#include "menu.hpp"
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

        void request_close() {
            if (!m_close_callback || m_close_callback())
                close();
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

        [[nodiscard]] virtual Insets safe_insets() const {
            return {};
        }

        virtual void show() = 0;
        virtual void hide() = 0;
        virtual void focus() = 0;
        [[nodiscard]] virtual bool is_focused() const = 0;

        virtual void set_title(const std::string& title) const = 0;
        virtual void set_size(int width, int height) = 0;

        [[nodiscard]] virtual Vector2 position() const {
            return {};
        }

        virtual void set_position(const Vector2& position) {}

        virtual void set_opacity(f32 opacity) {}

        virtual void set_on_top(bool on_top) {}

        virtual void minimize() {}

        virtual void toggle_maximized() {}

        [[nodiscard]] virtual bool is_maximized() const {
            return false;
        }

        [[nodiscard]] virtual bool has_system_buttons() const {
            return m_configuration.title_bar == TitleBar::System;
        }

        [[nodiscard]] virtual f32 system_buttons_width() const {
            return 0.0f;
        }

        virtual void set_edited(bool edited) {}

        virtual void request_attention() {}

        [[nodiscard]] virtual bool has_system_menus() const {
            return false;
        }

        virtual void set_menu_bar(std::vector<Menu> menus) {}

        virtual void show_menu(std::vector<MenuItem> items, const Vector2& at, std::function<void()> closed) {}

        virtual void set_input(Input* input) {}

        virtual void set_relative_mouse_mode(bool enabled) {}

        virtual void set_cursor(Cursor cursor) {}

        virtual void start_text_input(const Vector2& caret, f32 line_height) {}

        virtual void stop_text_input() {}

        using DragTest = std::function<bool(const Vector2&)>;

        void set_drag_test(DragTest is_drag_area) {
            m_is_drag_area = std::move(is_drag_area);
        }

        void set_close_callback(std::function<bool()> can_close) {
            m_close_callback = std::move(can_close);
        }

        void set_drop_callback(std::function<void(const std::filesystem::path&)> dropped) {
            m_drop_callback = std::move(dropped);
        }

        void set_blocked_callback(std::function<void()> draw) {
            m_blocked_callback = std::move(draw);
        }

        void draw_like(const Window& other) {
            m_blocked_callback = other.m_blocked_callback;
        }

        void set_origin(const Vector2& origin) noexcept {
            m_origin = origin;
        }

        using ResizeCallback = std::function<void(u32, u32)>;

        virtual void set_resize_callback(ResizeCallback callback) {
            m_resize_callback = std::move(callback);
        }

        static std::unique_ptr<Window> create();

      protected:
        bool m_open = true;
        WindowConfiguration m_configuration{};
        ResizeCallback m_resize_callback;
        DragTest m_is_drag_area;
        std::function<bool()> m_close_callback;
        std::function<void(const std::filesystem::path&)> m_drop_callback;
        std::function<void()> m_blocked_callback;
        Vector2 m_origin{};
    };
} // namespace star::platform
