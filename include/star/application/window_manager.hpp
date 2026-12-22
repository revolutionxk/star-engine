#pragma once
#include <memory>
#include <unordered_map>
#include <vector>

#include "star/platform/window.hpp"
#include "star/platform/window_config.hpp"

namespace star::platform {
    class Input;
}

namespace star::application {
    using WindowId = u32;
    constexpr WindowId INVALID_WINDOW_ID = 0;

    class WindowManager {
      public:
        WindowManager() = default;
        ~WindowManager() = default;

        WindowManager(const WindowManager&) = delete;
        WindowManager& operator=(const WindowManager&) = delete;

        WindowId create_window(const platform::WindowConfiguration& config);

        bool destroy_window(WindowId window_id);

        platform::Window* get_window(WindowId window_id) const;
        bool has_open_windows() const;
        void poll_events() const;
        void destroy_all();

        void set_input_manager(platform::Input* input_manager);

      private:
        struct WindowData {
            std::unique_ptr<platform::Window> window;
            bool is_main = false;
        };

        std::unordered_map<WindowId, WindowData> m_windows;
        WindowId m_main_window_id = INVALID_WINDOW_ID;
        WindowId m_next_window_id = 1;
        platform::Input* m_input_manager = nullptr;
    };
} // namespace star::application
