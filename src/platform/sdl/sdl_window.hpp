#pragma once
#include <optional>
#include <vector>

#include "SDL3/SDL.h"
#include "star/platform/window.hpp"

#ifdef STAR_PLATFORM_MACOS
    #include "../macos/macos_window.hpp"
#endif

namespace star::platform {
    class Input;
} // namespace star::platform

namespace star::platform::sdl {
    class SDLInput;
}

namespace star::platform::sdl {
    class SDLWindow final : public Window {
        using Super = Window;

      public:
        SDLWindow();
        ~SDLWindow() override;

        bool create(const WindowConfiguration& config) override;
        void destroy() override;

        void poll_events() override;
        void set_resize_callback(ResizeCallback callback) override;
        void* handle() const override;
        void* native_handle() const override;
        void* display_handle() const override;
        NativeWindowHandleType native_handle_type() const override;

        PlatformData platform_data() override;

        Vector2 size() const override;
        f32 pixel_density() const override;
        [[nodiscard]] Insets safe_insets() const override;
        void show() override;
        void hide() override;
        void focus() override;
        bool is_focused() const override;
        void set_title(const std::string& title) const override;
        void set_size(int width, int height) override;
        Vector2 position() const override;
        void set_position(const Vector2& position) override;
        void set_opacity(f32 opacity) override;
        void set_on_top(bool on_top) override;
        void minimize() override;
        void toggle_maximized() override;
        bool is_maximized() const override;
        bool has_system_buttons() const override;
        f32 system_buttons_width() const override;
        void set_edited(bool edited) override;
        void request_attention() override;

        bool has_system_menus() const override;
        void set_menu_bar(std::vector<Menu> menus) override;
        void show_menu(std::vector<MenuItem> items, const Vector2& at, std::function<void()> closed) override;

        void set_input(Input* input) override;
        void set_relative_mouse_mode(bool enabled) override;
        void set_cursor(Cursor cursor) override;
        void start_text_input(const Vector2& caret, f32 line_height) override;
        void stop_text_input() override;

      private:
        struct PendingMenu {
            std::vector<MenuItem> items;
            Vector2 at;
            std::function<void()> closed;
        };

        static void deliver_events();
        static SDLWindow* target_of(const SDL_Event& event);
        static bool on_event_pushed(void* user_data, SDL_Event* event);
        static SDL_HitTestResult hit_test(SDL_Window* window, const SDL_Point* point, void* user_data);

        void customize_title_bar();
        void process_event(SDL_Event event);
        void send_to_imgui(SDL_Event event) const;
        void announce_size();
        void draw_while_blocked();
        void run_pending_menu();

        static std::vector<SDLWindow*> s_windows;
        static bool s_is_polling;
        static bool s_is_in_background;

        SDL_Window* m_window = nullptr;
        std::array<SDL_Cursor*, static_cast<std::size_t>(Cursor::Count)> m_cursors{};
        SDLInput* m_input = nullptr;
        Vector2 m_announced_size{};
        const void* m_announced_surface = nullptr;
        std::optional<PendingMenu> m_pending_menu;
#ifdef STAR_PLATFORM_APPLE
        SDL_MetalView m_metal_view = nullptr;
#endif
#ifdef STAR_PLATFORM_MACOS
        std::unique_ptr<macos::TitleBar> m_title_bar;
        std::unique_ptr<macos::MenuFrames> m_menu_frames;
#endif
    };
} // namespace star::platform::sdl
