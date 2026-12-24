#include "sdl_window.hpp"

#include <imgui.h>

#include "backends/imgui_impl_sdl3.h"
#include "sdl_input.hpp"

#ifdef STAR_PLATFORM_WINDOWS
    #include "star/core/platform_win32.hpp"

extern "C" __declspec(dllimport) HRESULT WINAPI DwmSetWindowAttribute(HWND window, DWORD attribute, LPCVOID value,
                                                                      DWORD size);
#endif
#ifdef STAR_PLATFORM_MACOS
    #include "../macos/macos_menu.hpp"
#endif

namespace star::platform::sdl {
    constexpr int RESIZE_BORDER = 6;
    constexpr Sint32 BACKGROUND_WAIT = 100;

    std::vector<SDLWindow*> SDLWindow::s_windows;
    bool SDLWindow::s_is_polling = false;
    bool SDLWindow::s_is_in_background = false;

#ifdef STAR_PLATFORM_MACOS
    static void* cocoa_window(SDL_Window* window) {
        return SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    }
#endif

    SDLWindow::SDLWindow() {
        s_windows.push_back(this);
        if (s_windows.size() == 1) {
            SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
            SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
            SDL_SetHintWithPriority("SDL_BORDERLESS_WINDOWED_STYLE", "1", SDL_HINT_OVERRIDE);
#ifdef STAR_PLATFORM_ANDROID
            SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
            if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
                STAR_LOG_ERROR(LogCategory::Platform, "Failed to initialize SDL: {}", SDL_GetError());
            }
        }
    }

    SDLWindow::~SDLWindow() {
        destroy();
        std::erase(s_windows, this);
        if (s_windows.empty()) {
            SDL_Quit();
        }
    }

    static bool is_on_a_display(const Vector2& position, const Vector2& size) {
        const SDL_Rect area{static_cast<int>(position.x), static_cast<int>(position.y), static_cast<int>(size.x),
                            static_cast<int>(size.y)};
        SDL_Rect display{};
        return SDL_GetDisplayBounds(SDL_GetDisplayForRect(&area), &display) && SDL_HasRectIntersection(&area, &display);
    }

    bool SDLWindow::create(const WindowConfiguration& config) {
        auto flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef STAR_PLATFORM_ANDROID
        flags |= SDL_WINDOW_FULLSCREEN;
#endif

        if (config.video_mode.resizable) {
            flags |= SDL_WINDOW_RESIZABLE;
        }

        switch (config.video_mode.mode) {
            case WindowMode::Fullscreen:
                flags |= SDL_WINDOW_FULLSCREEN;
                break;
            case WindowMode::Borderless:
                flags |= SDL_WINDOW_BORDERLESS;
                break;
            case WindowMode::Windowed:
            default:
#ifndef STAR_PLATFORM_MACOS
                if (config.title_bar == TitleBar::Custom)
                    flags |= SDL_WINDOW_BORDERLESS;
#endif
                break;
        }

        if (config.position || config.starts_hidden)
            flags |= SDL_WINDOW_HIDDEN;
        m_window = SDL_CreateWindow(config.title.c_str(), config.video_mode.size.x, config.video_mode.size.y, flags);

        if (!m_window) {
            STAR_LOG_ERROR(LogCategory::Platform, "Failed to create SDL window: {}", SDL_GetError());
            return false;
        }

#ifdef STAR_PLATFORM_APPLE
        const bool has_display = SDL_strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0;
        m_metal_view = has_display ? SDL_Metal_CreateView(m_window) : nullptr;
        if (has_display && !m_metal_view) {
            STAR_LOG_ERROR(LogCategory::Platform, "Failed to create SDL Metal view: {}", SDL_GetError());
            SDL_DestroyWindow(m_window);
            m_window = nullptr;
            return false;
        }
#endif

        STAR_LOG_INFO(LogCategory::Platform, "SDL window created: {}x{}", config.video_mode.size.x,
                      config.video_mode.size.y);

        Super::create(config);
        SDL_AddEventWatch(&SDLWindow::on_event_pushed, this);
#ifdef STAR_PLATFORM_MACOS
        m_menu_frames = std::make_unique<macos::MenuFrames>([this] { draw_while_blocked(); });
#endif
        if (config.title_bar == TitleBar::Custom) {
            customize_title_bar();
            set_size(static_cast<int>(config.video_mode.size.x), static_cast<int>(config.video_mode.size.y));
        }
        if (config.position) {
            if (is_on_a_display(*config.position, config.video_mode.size))
                set_position(*config.position);
            SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, config.takes_focus ? "1" : "0");
            SDL_ShowWindow(m_window);
            SDL_ResetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN);
        }
        return true;
    }

    void SDLWindow::customize_title_bar() {
#ifdef STAR_PLATFORM_MACOS
        m_title_bar = std::make_unique<macos::TitleBar>(cocoa_window(m_window), [this](const Vector2& point) {
            return m_is_drag_area && m_is_drag_area(point * pixel_density());
        });
#else
        SDL_SetWindowHitTest(m_window, &SDLWindow::hit_test, this);
#endif
#ifdef STAR_PLATFORM_WINDOWS
        constexpr DWORD CORNER_PREFERENCE = 33;
        constexpr DWORD ROUND = 2;
        DwmSetWindowAttribute(static_cast<HWND>(native_handle()), CORNER_PREFERENCE, &ROUND, sizeof(ROUND));
#endif
    }

    SDL_HitTestResult SDLWindow::hit_test(SDL_Window* window, const SDL_Point* point, void* user_data) {
        const auto& self = *static_cast<SDLWindow*>(user_data);
        const auto flags = SDL_GetWindowFlags(window);
        if ((flags & SDL_WINDOW_RESIZABLE) && !(flags & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
            int width = 0;
            int height = 0;
            SDL_GetWindowSize(window, &width, &height);
            static constexpr SDL_HitTestResult EDGES[3][3]{
                {SDL_HITTEST_RESIZE_TOPLEFT, SDL_HITTEST_RESIZE_TOP, SDL_HITTEST_RESIZE_TOPRIGHT},
                {SDL_HITTEST_RESIZE_LEFT, SDL_HITTEST_NORMAL, SDL_HITTEST_RESIZE_RIGHT},
                {SDL_HITTEST_RESIZE_BOTTOMLEFT, SDL_HITTEST_RESIZE_BOTTOM, SDL_HITTEST_RESIZE_BOTTOMRIGHT},
            };
            const auto edge = [](const int place, const int size) {
                return place < RESIZE_BORDER ? 0 : place >= size - RESIZE_BORDER ? 2 : 1;
            };
            if (const auto result = EDGES[edge(point->y, height)][edge(point->x, width)]; result != SDL_HITTEST_NORMAL)
                return result;
        }
        const Vector2 place{static_cast<f32>(point->x), static_cast<f32>(point->y)};
        return self.m_is_drag_area && self.m_is_drag_area(place * self.pixel_density()) ? SDL_HITTEST_DRAGGABLE
                                                                                        : SDL_HITTEST_NORMAL;
    }

    bool SDLWindow::on_event_pushed(void* user_data, SDL_Event* event) {
        auto& self = *static_cast<SDLWindow*>(user_data);
        if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND)
            s_is_in_background = true;
        else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND)
            s_is_in_background = false;
        if (event->type == SDL_EVENT_WINDOW_EXPOSED && event->window.windowID == SDL_GetWindowID(self.m_window))
            self.draw_while_blocked();
        return true;
    }

    void SDLWindow::draw_while_blocked() {
        if (!s_is_polling || !m_blocked_callback)
            return;
        announce_size();
        m_blocked_callback();
    }

    void SDLWindow::announce_size() {
        const auto current = size();
        const auto* surface = native_handle();
        if (current == m_announced_size && surface == m_announced_surface)
            return;
        m_announced_size = current;
        m_announced_surface = surface;
        STAR_LOG_DEBUG(LogCategory::Platform, "Window resized to {}x{}", current.x, current.y);
        if (m_resize_callback)
            m_resize_callback(static_cast<u32>(current.x), static_cast<u32>(current.y));
    }

    void SDLWindow::destroy() {
        if (!m_window) {
            return;
        }

        SDL_RemoveEventWatch(&SDLWindow::on_event_pushed, this);
#ifdef STAR_PLATFORM_MACOS
        m_menu_frames.reset();
        m_title_bar.reset();
#endif
#ifdef STAR_PLATFORM_APPLE
        if (m_metal_view) {
            SDL_Metal_DestroyView(m_metal_view);
            m_metal_view = nullptr;
        }
#endif

        for (auto*& cursor : m_cursors)
            SDL_DestroyCursor(std::exchange(cursor, nullptr));

        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }

    void SDLWindow::set_resize_callback(ResizeCallback callback) {
        m_resize_callback = std::move(callback);
    }

    void SDLWindow::poll_events() {
        if (!m_window)
            return;

        s_is_polling = true;
        deliver_events();
        while (s_is_in_background) {
            SDL_WaitEventTimeout(nullptr, BACKGROUND_WAIT);
            deliver_events();
        }
        announce_size();
        for (std::size_t i = 0; i < s_windows.size(); ++i)
            s_windows[i]->run_pending_menu();
        s_is_polling = false;
    }

    void SDLWindow::deliver_events() {
        SDL_Event event;
        while (SDL_PollEvent(&event))
            if (auto* target = target_of(event))
                target->process_event(event);
    }

    SDLWindow* SDLWindow::target_of(const SDL_Event& event) {
        const auto* window = SDL_GetWindowFromEvent(&event);
        const auto it = std::ranges::find(s_windows, window, [](const auto* known) { return known->m_window; });
        if (it != s_windows.end())
            return *it;
        return window || s_windows.empty() ? nullptr : s_windows.front();
    }

    void SDLWindow::send_to_imgui(SDL_Event event) const {
        const auto main = SDL_GetWindowID(s_windows.front()->m_window);
        if (m_origin != Vector2::zero()) {
            switch (event.type) {
                case SDL_EVENT_MOUSE_MOTION:
                    event.motion.windowID = main;
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    event.button.windowID = main;
                    break;
                case SDL_EVENT_MOUSE_WHEEL:
                    event.wheel.windowID = main;
                    break;
                case SDL_EVENT_KEY_DOWN:
                case SDL_EVENT_KEY_UP:
                    event.key.windowID = main;
                    break;
                case SDL_EVENT_WINDOW_MOUSE_ENTER:
                    event.window.windowID = main;
                    break;
                default:
                    break;
            }
        }
        ImGui_ImplSDL3_ProcessEvent(&event);
    }

    static void move_to_origin(SDL_Event& event, const Vector2& origin) {
        const auto move = [&origin](f32& x, f32& y) {
            x += origin.x;
            y += origin.y;
        };
        if (event.type == SDL_EVENT_MOUSE_MOTION)
            move(event.motion.x, event.motion.y);
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            move(event.button.x, event.button.y);
    }

    void SDLWindow::process_event(SDL_Event event) {
        move_to_origin(event, m_origin);
        const bool in_relative_mode = SDL_GetWindowRelativeMouseMode(m_window);
        const bool is_release = event.type == SDL_EVENT_MOUSE_BUTTON_UP || event.type == SDL_EVENT_KEY_UP;
        if (ImGui::GetCurrentContext() && (!in_relative_mode || is_release))
            send_to_imgui(event);
        if (m_input)
            m_input->process_event(event);

        switch (event.type) {
            case SDL_EVENT_QUIT:
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                STAR_LOG_INFO(LogCategory::Platform, "Window close requested");
                request_close();
                break;
            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                announce_size();
                break;
            case SDL_EVENT_DROP_FILE:
                if (m_drop_callback && event.drop.data)
                    m_drop_callback(std::filesystem::path{reinterpret_cast<const char8_t*>(event.drop.data)});
                break;
            default:
                break;
        }
    }

    void SDLWindow::run_pending_menu() {
        if (!m_pending_menu)
            return;
        const auto menu = std::move(*m_pending_menu);
        m_pending_menu.reset();
#ifdef STAR_PLATFORM_MACOS
        macos::run_menu(cocoa_window(m_window), menu.items, menu.at / pixel_density());
#endif
        if (menu.closed)
            menu.closed();
    }

    void* SDLWindow::handle() const {
        return m_window;
    }

    void* SDLWindow::native_handle() const {
        if (!m_window) {
            return nullptr;
        }

#ifdef STAR_PLATFORM_WINDOWS
        const auto hwnd = static_cast<HWND>(
            SDL_GetPointerProperty(SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));

        return hwnd;
#elifdef STAR_PLATFORM_LINUX
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0) {
            const auto x11_window =
                SDL_GetNumberProperty(SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
            return reinterpret_cast<void*>(static_cast<uintptr_t>(x11_window));
        }
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0) {
            const auto surface = static_cast<struct wl_surface*>(SDL_GetPointerProperty(
                SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
            return surface;
        }
#elifdef STAR_PLATFORM_ANDROID
        return SDL_GetPointerProperty(SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER,
                                      nullptr);
#elifdef STAR_PLATFORM_APPLE
        return m_metal_view ? SDL_Metal_GetLayer(m_metal_view) : nullptr;
#endif
        return nullptr;
    }

    void* SDLWindow::display_handle() const {
        if (!m_window) {
            return nullptr;
        }

#ifdef STAR_PLATFORM_LINUX
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0) {
            const auto xdisplay =
                SDL_GetPointerProperty(SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
            return xdisplay;
        }

        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0) {
            const auto display = static_cast<struct wl_display*>(SDL_GetPointerProperty(
                SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
            return display;
        }
#endif

        return nullptr;
    }

    PlatformData SDLWindow::platform_data() {
        return {native_handle(), display_handle(), native_handle_type()};
    }

    NativeWindowHandleType SDLWindow::native_handle_type() const {
#ifdef STAR_PLATFORM_WINDOWS
        return NativeWindowHandleType::Win32;
#elif defined(STAR_PLATFORM_LINUX)
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0) {
            return NativeWindowHandleType::X11;
        }
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0) {
            return NativeWindowHandleType::Wayland;
        }
#elif defined(STAR_PLATFORM_APPLE)
        return NativeWindowHandleType::Cocoa;
#endif
        return NativeWindowHandleType::Default;
    }

    Vector2 SDLWindow::size() const {
        if (!m_window) {
            return Vector2::zero();
        }

        i32 width, height;
        SDL_GetWindowSizeInPixels(m_window, &width, &height);
        return {static_cast<f32>(width), static_cast<f32>(height)};
    }

    Insets SDLWindow::safe_insets() const {
        SDL_Rect safe{};
        int width = 0;
        int height = 0;
        if (!m_window || !SDL_GetWindowSafeArea(m_window, &safe) || !SDL_GetWindowSize(m_window, &width, &height))
            return {};
        return {.left = static_cast<f32>(safe.x),
                .top = static_cast<f32>(safe.y),
                .right = static_cast<f32>(width - safe.x - safe.w),
                .bottom = static_cast<f32>(height - safe.y - safe.h)};
    }

    f32 SDLWindow::pixel_density() const {
        if (!m_window) {
            return 1.0f;
        }

        const f32 density = SDL_GetWindowPixelDensity(m_window);
        return density > 0.0f ? density : 1.0f;
    }

    void SDLWindow::show() {
        if (m_window)
            SDL_ShowWindow(m_window);
    }

    void SDLWindow::hide() {
        if (m_window)
            SDL_HideWindow(m_window);
    }

    void SDLWindow::focus() {
        if (m_window)
            SDL_RaiseWindow(m_window);
    }

    bool SDLWindow::is_focused() const {
        return m_window && (SDL_GetWindowFlags(m_window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    }

    void SDLWindow::set_title(const std::string& title) const {
        if (!m_window) {
            return;
        }

        SDL_SetWindowTitle(m_window, title.c_str());
    }

    void SDLWindow::set_size(const int width, const int height) {
        if (!m_window) {
            return;
        }

        SDL_SetWindowSize(m_window, width, height);
    }

    Vector2 SDLWindow::position() const {
        int x = 0;
        int y = 0;
        SDL_GetWindowPosition(m_window, &x, &y);
        return {static_cast<f32>(x), static_cast<f32>(y)};
    }

    void SDLWindow::set_position(const Vector2& position) {
        SDL_SetWindowPosition(m_window, static_cast<int>(position.x), static_cast<int>(position.y));
    }

    void SDLWindow::set_opacity(const f32 opacity) {
        SDL_SetWindowOpacity(m_window, opacity);
    }

    void SDLWindow::set_on_top(const bool on_top) {
        SDL_SetWindowAlwaysOnTop(m_window, on_top);
    }

    void SDLWindow::minimize() {
        SDL_MinimizeWindow(m_window);
    }

    void SDLWindow::toggle_maximized() {
        is_maximized() ? SDL_RestoreWindow(m_window) : SDL_MaximizeWindow(m_window);
    }

    bool SDLWindow::is_maximized() const {
        return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_MAXIMIZED) != 0;
    }

    bool SDLWindow::has_system_buttons() const {
#ifdef STAR_PLATFORM_MACOS
        return true;
#else
        return Super::has_system_buttons();
#endif
    }

    f32 SDLWindow::system_buttons_width() const {
#ifdef STAR_PLATFORM_MACOS
        if (m_title_bar)
            return m_title_bar->buttons_width() * pixel_density();
#endif
        return 0.0f;
    }

    void SDLWindow::set_edited(const bool edited) {
#ifdef STAR_PLATFORM_MACOS
        macos::set_edited(cocoa_window(m_window), edited);
#endif
    }

    void SDLWindow::request_attention() {
        SDL_FlashWindow(m_window, SDL_FLASH_UNTIL_FOCUSED);
    }

    bool SDLWindow::has_system_menus() const {
#ifdef STAR_PLATFORM_MACOS
        return true;
#else
        return false;
#endif
    }

    void SDLWindow::set_menu_bar(std::vector<Menu> menus) {
#ifdef STAR_PLATFORM_MACOS
        macos::set_menu_bar(std::move(menus));
#endif
    }

    void SDLWindow::show_menu(std::vector<MenuItem> items, const Vector2& at, std::function<void()> closed) {
        m_pending_menu.emplace(std::move(items), at, std::move(closed));
    }

    void SDLWindow::set_input(Input* input) {
        m_input = dynamic_cast<SDLInput*>(input);
    }

    void SDLWindow::set_relative_mouse_mode(const bool enabled) {
        SDL_SetWindowRelativeMouseMode(m_window, enabled);
    }

    void SDLWindow::set_cursor(const Cursor cursor) {
        static constexpr std::array SYSTEM_CURSORS{
            SDL_SYSTEM_CURSOR_DEFAULT,   SDL_SYSTEM_CURSOR_TEXT,        SDL_SYSTEM_CURSOR_POINTER,
            SDL_SYSTEM_CURSOR_MOVE,      SDL_SYSTEM_CURSOR_EW_RESIZE,   SDL_SYSTEM_CURSOR_NS_RESIZE,
            SDL_SYSTEM_CURSOR_CROSSHAIR, SDL_SYSTEM_CURSOR_NOT_ALLOWED,
        };
        const auto index = static_cast<std::size_t>(cursor);
        if (!m_cursors[index])
            m_cursors[index] = SDL_CreateSystemCursor(SYSTEM_CURSORS[index]);
        SDL_SetCursor(m_cursors[index]);
    }

    void SDLWindow::start_text_input(const Vector2& caret, const f32 line_height) {
        const f32 density = pixel_density();
        const SDL_Rect area{static_cast<int>(caret.x / density), static_cast<int>(caret.y / density), 1,
                            static_cast<int>(line_height / density)};
        SDL_SetTextInputArea(m_window, &area, 0);
        SDL_StartTextInput(m_window);
    }

    void SDLWindow::stop_text_input() {
        SDL_StopTextInput(m_window);
    }
} // namespace star::platform::sdl
