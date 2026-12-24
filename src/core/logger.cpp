#include "star/core/logger.hpp"

#include <array>
#include <filesystem>
#include <memory>

#include <spdlog/sinks/dist_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include "star/core/platform.hpp"
#ifdef STAR_PLATFORM_ANDROID
    #include <spdlog/sinks/android_sink.h>
#endif

namespace star {
    constexpr std::size_t MAX_LOG_FILE_SIZE = 5 * 1024 * 1024;
    constexpr std::size_t KEPT_LOG_FILES = 3;

    struct Logging {
        std::shared_ptr<spdlog::sinks::dist_sink_mt> sinks{std::make_shared<spdlog::sinks::dist_sink_mt>()};
        std::array<std::shared_ptr<spdlog::logger>, static_cast<std::size_t>(LogCategory::Count)> loggers;

        Logging() {
            for (std::size_t i = 0; i < loggers.size(); ++i) {
                loggers[i] =
                    std::make_shared<spdlog::logger>(std::string{to_string(static_cast<LogCategory>(i))}, sinks);
                loggers[i]->set_level(spdlog::level::trace);
                loggers[i]->flush_on(spdlog::level::err);
            }
        }
    };

    static Logging& logging() {
        static Logging instance;
        return instance;
    }

    static spdlog::level::level_enum to_spdlog(const LogLevel level) {
        return static_cast<spdlog::level::level_enum>(level);
    }

    void Logger::initialize(const LogLevel console_level, const LogLevel file_level, const std::string& log_file) {
#ifdef STAR_PLATFORM_ANDROID
        const auto console = std::make_shared<spdlog::sinks::android_sink_mt>("star");
        console->set_pattern("[%n] %v");
#else
        const auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        console->set_pattern("%^[%T] [%n] [%l]%$ %v");
#endif
        console->set_level(to_spdlog(console_level));

        const auto file =
            std::make_shared<spdlog::sinks::rotating_file_sink_mt>(log_file, MAX_LOG_FILE_SIZE, KEPT_LOG_FILES);
        file->set_level(to_spdlog(file_level));
        file->set_pattern("[%Y-%m-%d %T.%e] [%n] [%l] [thread %t] %v");

        if (file_level >= LogLevel::Info)
            for (const auto& logger : logging().loggers)
                logger->flush_on(to_spdlog(file_level));

        logging().sinks->set_sinks({console, file});
        STAR_LOG_INFO(LogCategory::Core, "Logging to {}", log_file);
    }

    void Logger::shutdown() {
        auto& sinks = *logging().sinks;
        sinks.flush();
        sinks.set_sinks({});
    }

    spdlog::logger& Logger::of(const LogCategory category) {
        return *logging().loggers[static_cast<std::size_t>(category)];
    }

    void Logger::set_level(const LogCategory category, const LogLevel level) {
        of(category).set_level(to_spdlog(level));
    }

    void Logger::add_sink(const spdlog::sink_ptr& sink) {
        logging().sinks->add_sink(sink);
    }

    void Logger::remove_sink(const spdlog::sink_ptr& sink) {
        logging().sinks->remove_sink(sink);
    }

    std::string_view to_string(const LogCategory category) {
        switch (category) {
            case LogCategory::Core:
                return "CORE";
            case LogCategory::Application:
                return "APPLICATION";
            case LogCategory::Platform:
                return "PLATFORM";
            case LogCategory::Rendering:
                return "RENDER";
            case LogCategory::Physics:
                return "PHYSICS";
            case LogCategory::Audio:
                return "AUDIO";
            case LogCategory::Resources:
                return "RESOURCE";
            case LogCategory::Scripting:
                return "SCRIPT";
            case LogCategory::Network:
                return "NETWORK";
            case LogCategory::Editor:
                return "EDITOR";
            case LogCategory::Game:
                return "GAME";
            case LogCategory::Scene:
                return "SCENE";
            case LogCategory::Graphics:
                return "GRAPHICS";
            case LogCategory::Ui:
                return "UI";
            case LogCategory::Count:
                break;
        }
        return "UNKNOWN";
    }
} // namespace star
