#include "star/application/application.hpp"

#include <spdlog/fmt/ranges.h>

#include "star/application/command_line_args.hpp"
#include "star/application/window_manager.hpp"
#include "star/graphics/device.hpp"
#include "star/platform/input/input.hpp"
#include "star/rendering/renderer.hpp"
#include "star/scene/scene_manager.hpp"

namespace star::application {
    Application* Application::s_instance = nullptr;

    Application::Application(const CommandLineArgs& args, ApplicationConfig config) : m_config(std::move(config)) {
        Logger::initialize(LogLevel::Debug, m_config.log_file_level, m_config.log_file);

        STAR_ASSERT(!s_instance, "There can be only one application");
        s_instance = this;

        m_config.command_line_args = args;
        STAR_LOG_INFO(LogCategory::Application, "Starting {} {}", args.executable_path(), fmt::join(args.all(), " "));

        m_input = platform::Input::create();
        m_window_manager = std::make_unique<WindowManager>(*m_input, [this] { draw_while_blocked(); });
        m_jobs = std::make_unique<JobSystem>();
        m_game_loop = std::make_unique<GameLoop>(GameLoopConfig{.fixed_timestep = m_config.fixed_timestep,
                                                                .target_fps = m_config.max_fps,
                                                                .rests_deeply = m_config.has_no_screen});
    }

    Application::~Application() {
        shutdown_subsystems();
        Logger::shutdown();
        s_instance = nullptr;
    }

    void Application::shutdown_subsystems() {
        for (const auto& window : m_app_windows)
            window->shutdown();
        m_app_windows.clear();

        m_window_manager.reset();
        m_input.reset();
        m_jobs.reset();
    }

    i32 Application::run() {
        i32 code = EXIT_FAILURE;
        try {
            if (on_initialize()) {
                m_game_loop->run([this](const f32 fixed_dt) { fixed_update_frame(fixed_dt); },
                                 [this](const f32 delta_time) { update_frame(delta_time); },
                                 [this](const f32 alpha) { render_frame(alpha); },
                                 [this] { return m_running && m_window_manager->has_open_windows(); });
                code = m_exit_code;
            } else {
                STAR_LOG_ERROR(LogCategory::Application, "The application could not start");
            }
        } catch (const std::exception& e) {
            STAR_LOG_ERROR(LogCategory::Application, "Unhandled exception: {}", e.what());
        } catch (...) {
            STAR_LOG_ERROR(LogCategory::Application, "Unhandled unknown exception");
        }

        on_shutdown();
        shutdown_subsystems();
        return code;
    }

    void Application::update_frame(const f32 delta_time) {
        m_input->begin_frame();
        if (!m_is_polling) {
            m_is_polling = true;
            m_window_manager->poll_events();
            m_is_polling = false;
        }

        for (const auto& app_window : m_app_windows) {
            if (app_window->is_open()) {
                app_window->update(delta_time);
            }
        }

        on_update(delta_time);
    }

    void Application::draw_while_blocked() {
        if (!m_is_polling || m_is_drawing_blocked)
            return;
        m_is_drawing_blocked = true;
        m_game_loop->step();
        m_is_drawing_blocked = false;
    }

    void Application::fixed_update_frame(const f32 fixed_dt) {
        for (const auto& app_window : m_app_windows) {
            if (app_window->is_open()) {
                app_window->fixed_update(fixed_dt);
            }
        }

        on_fixed_update(fixed_dt);
    }

    void Application::render_frame(const f32 alpha) const {
        const auto delta_time = m_game_loop->delta_time();

        for (const auto& app_window : m_app_windows) {
            if (app_window->is_open()) {
                app_window->render(delta_time, alpha);
            }
        }
    }

} // namespace star::application
