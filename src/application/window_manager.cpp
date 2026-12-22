#include "star/application/window_manager.hpp"

namespace star::application {
    WindowId WindowManager::create_window(const platform::WindowConfiguration& config) {
        auto window = platform::Window::create();
        if (!window) {
            STAR_LOG_ERROR(LogCategory::Application, "Failed to create platform window");
            return INVALID_WINDOW_ID;
        }

        if (!window->create(config)) {
            STAR_LOG_ERROR(LogCategory::Application, "Failed to create window with title: {}", config.title);
            return INVALID_WINDOW_ID;
        }

        WindowId window_id = m_next_window_id++;

        WindowData data;
        data.window = std::move(window);
        data.is_main = config.is_main;

        if (m_input_manager) {
            data.window->set_input_manager(m_input_manager);
        }

        m_windows[window_id] = std::move(data);

        if (config.is_main || m_main_window_id == INVALID_WINDOW_ID) {
            m_main_window_id = window_id;
            m_windows[window_id].is_main = true;
        }

        STAR_LOG_INFO(LogCategory::Application, "Window created with ID: {} (Main: {})", window_id, config.is_main);

        return window_id;
    }

    bool WindowManager::destroy_window(WindowId window_id) {
        const auto it = m_windows.find(window_id);
        if (it == m_windows.end()) {
            STAR_LOG_WARN(LogCategory::Application, "Attempted to destroy non-existent window: {}", window_id);
            return false;
        }

        if (it->second.window) {
            it->second.window->destroy();
        }

        const bool was_main = it->second.is_main;
        m_windows.erase(it);

        if (was_main && !m_windows.empty()) {
            m_main_window_id = m_windows.begin()->first;
            m_windows.begin()->second.is_main = true;
            STAR_LOG_INFO(LogCategory::Application, "Main window changed to ID: {}", m_main_window_id);
        } else if (m_windows.empty()) {
            m_main_window_id = INVALID_WINDOW_ID;
        }

        STAR_LOG_INFO(LogCategory::Application, "Window destroyed: {}", window_id);
        return true;
    }

    platform::Window* WindowManager::get_window(const WindowId window_id) const {
        const auto it = m_windows.find(window_id);
        return it != m_windows.end() ? it->second.window.get() : nullptr;
    }

    bool WindowManager::has_open_windows() const {
        for (const auto& [window, is_main] : m_windows | std::views::values) {
            if (window && window->is_opened()) {
                return true;
            }
        }
        return false;
    }

    void WindowManager::poll_events() const {
        for (const auto& [window, is_main] : m_windows | std::views::values) {
            if (window && window->is_opened()) {
                window->poll_events();
            }
        }
    }

    void WindowManager::destroy_all() {
        STAR_LOG_INFO(LogCategory::Application, "Destroying all windows ({} total)", m_windows.size());

        for (auto& [window, is_main] : m_windows | std::views::values) {
            if (window) {
                window->destroy();
            }
        }

        m_windows.clear();
        m_main_window_id = INVALID_WINDOW_ID;
    }

    void WindowManager::set_input_manager(platform::Input* input_manager) {
        m_input_manager = input_manager;
        
        for (auto& [window, is_main] : m_windows | std::views::values) {
            if (window) {
                window->set_input_manager(input_manager);
            }
        }
        
        STAR_LOG_INFO(LogCategory::Application, "Input manager configured for {} windows", m_windows.size());
    }
} // namespace star::application
