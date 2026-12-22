#pragma once

#include <memory>
#include <unordered_map>

#include "star/core/types.hpp"
#include "star/platform/window.hpp"
#include "star/platform/window_config.hpp"

namespace star::platform {
    class Input;
} // namespace star::platform

namespace star::application {
    using WindowId = u32;
    inline constexpr WindowId INVALID_WINDOW_ID = 0;

    class WindowManager {
      public:
        explicit WindowManager(platform::Input& input) : m_input(input) {}

        WindowManager(const WindowManager&) = delete;
        WindowManager& operator=(const WindowManager&) = delete;

        WindowId create_window(const platform::WindowConfiguration& config);
        void destroy_window(WindowId id);

        [[nodiscard]] platform::Window* window(WindowId id) const;
        [[nodiscard]] bool has_open_windows() const;

        void poll_events() const;

      private:
        platform::Input& m_input;
        std::unordered_map<WindowId, std::unique_ptr<platform::Window>> m_windows;
        WindowId m_next_id{INVALID_WINDOW_ID + 1};
    };
} // namespace star::application
