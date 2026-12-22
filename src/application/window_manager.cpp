#include "star/application/window_manager.hpp"

#include "star/core/common.hpp"

namespace star::application {
    WindowId WindowManager::create_window(const platform::WindowConfiguration& config) {
        auto window = platform::Window::create();
        if (!window->create(config)) {
            STAR_LOG_ERROR(LogCategory::Application, "The window '{}' could not be created", config.title);
            return INVALID_WINDOW_ID;
        }

        window->set_input(&m_input);
        window->set_blocked_callback(m_draw_while_blocked);
        const WindowId id = m_next_id++;
        m_windows.emplace(id, std::move(window));
        return id;
    }

    void WindowManager::destroy_window(const WindowId id) {
        m_windows.erase(id);
    }

    platform::Window* WindowManager::window(const WindowId id) const {
        const auto it = m_windows.find(id);
        return it != m_windows.end() ? it->second.get() : nullptr;
    }

    bool WindowManager::has_open_windows() const {
        return std::ranges::any_of(m_windows | std::views::values,
                                   [](const auto& window) { return window->is_open(); });
    }

    void WindowManager::poll_events() const {
        for (const auto& window : m_windows | std::views::values)
            if (window->is_open())
                window->poll_events();
    }
} // namespace star::application
