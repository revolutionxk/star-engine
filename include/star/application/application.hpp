#pragma once

#include <cstdlib>

#include "app_window.hpp"
#include "application_config.hpp"
#include "game_loop.hpp"
#include "star/core/job_system.hpp"
#include "star/platform/system.hpp"

namespace star::platform {
    class Input;
} // namespace star::platform

namespace star::application {
    class Application {
      public:
        explicit Application(const CommandLineArgs& args, ApplicationConfig config = {});
        virtual ~Application();

        i32 run();

        void quit(const i32 exit_code = EXIT_SUCCESS) noexcept {
            m_exit_code = exit_code;
            m_running = false;
        }

        template<typename T, typename... Args>
        T* create_window(Args&&... args) {
            static_assert(std::is_base_of_v<AppWindow, T>, "T must derive from AppWindow");
            auto window = std::make_unique<T>(std::forward<Args>(args)...);
            T* ptr = window.get();

            if (!window->initialize())
                return nullptr;
            m_app_windows.push_back(std::move(window));
            return ptr;
        }

        [[nodiscard]] WindowManager& windows() const {
            return *m_window_manager;
        }

        [[nodiscard]] platform::Input& input() const {
            return *m_input;
        }

        [[nodiscard]] const ApplicationConfig& config() const {
            return m_config;
        }

        [[nodiscard]] const CommandLineArgs& command_line_args() const {
            return m_config.command_line_args;
        }

        [[nodiscard]] JobSystem& jobs() const {
            return *m_jobs;
        }

        [[nodiscard]] GameLoop& game_loop() const {
            return *m_game_loop;
        }

        static Application& instance() {
            return *s_instance;
        }

        static bool has_instance() {
            return s_instance != nullptr;
        }

      protected:
        virtual bool on_initialize() {
            return true;
        }

        virtual void on_shutdown() {}

        virtual void on_fixed_update(f32 /*fixed_dt*/) {}

        virtual void on_update(f32 /*delta_time*/) {}

      private:
        void shutdown_subsystems();
        void update_frame(f32 delta_time);
        void fixed_update_frame(f32 fixed_dt);
        void render_frame(f32 alpha) const;
        void draw_while_blocked();

        ApplicationConfig m_config;

        std::unique_ptr<platform::Input> m_input;
        std::unique_ptr<WindowManager> m_window_manager;
        std::vector<std::unique_ptr<AppWindow>> m_app_windows;
        std::unique_ptr<GameLoop> m_game_loop;
        std::unique_ptr<JobSystem> m_jobs;

        bool m_running{true};
        i32 m_exit_code{EXIT_SUCCESS};
        bool m_is_polling{false};
        bool m_is_drawing_blocked{false};
        static Application* s_instance;
    };
} // namespace star::application

#if defined(STAR_PLATFORM_WINDOWS) && !defined(STAR_CONSOLE_APPLICATION)
    #define STAR_MAIN(entry)                                                                                           \
        extern "C" int __stdcall WinMain(void*, void*, char*, int) {                                                   \
            return entry(star::application::CommandLineArgs(__argc, const_cast<const char**>(__argv)));                \
        }
#elif defined(STAR_PLATFORM_ANDROID)
    #define STAR_MAIN(entry)                                                                                           \
        extern "C" [[gnu::visibility("default"), gnu::used]] int SDL_main(int argc, char** argv) {                     \
            std::_Exit(entry(star::application::CommandLineArgs(argc, const_cast<const char**>(argv))));               \
        }
#elif defined(STAR_PLATFORM_IOS)
    #define STAR_MAIN(entry)                                                                                           \
        int main(int argc, char** argv) {                                                                              \
            return star::platform::run_app(argc, argv, [](int count, char** values) -> int {                           \
                return entry(star::application::CommandLineArgs(count, const_cast<const char**>(values)));             \
            });                                                                                                        \
        }
#else
    #define STAR_MAIN(entry)                                                                                           \
        int main(int argc, char** argv) {                                                                              \
            return entry(star::application::CommandLineArgs(argc, const_cast<const char**>(argv)));                    \
        }
#endif

#define STAR_RUN_APPLICATION(AppClass)                                                                                 \
    STAR_MAIN([](const star::application::CommandLineArgs& args) { return std::make_unique<AppClass>(args)->run(); })
