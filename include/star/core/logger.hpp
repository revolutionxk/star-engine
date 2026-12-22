#pragma once
#include <string>
#include <string_view>

#include <spdlog/common.h>
#include <spdlog/spdlog.h>

#include "types.hpp"

namespace star {
    enum class LogLevel {
        Trace = SPDLOG_LEVEL_TRACE,
        Debug = SPDLOG_LEVEL_DEBUG,
        Info = SPDLOG_LEVEL_INFO,
        Warn = SPDLOG_LEVEL_WARN,
        Error = SPDLOG_LEVEL_ERROR,
        Critical = SPDLOG_LEVEL_CRITICAL,
        Off = SPDLOG_LEVEL_OFF
    };

    enum class LogCategory : u8 {
        Core,
        Application,
        Platform,
        Rendering,
        Physics,
        Audio,
        Resources,
        Scripting,
        Network,
        Editor,
        Game,
        Scene,
        Graphics,
        Ui,
        Count
    };

    class Logger {
      public:
        static void initialize(LogLevel console_level = LogLevel::Info, LogLevel file_level = LogLevel::Trace,
                               const std::string& log_file = "logs/star_engine.log");
        static void shutdown();

        [[nodiscard]] static spdlog::logger& of(LogCategory category);

        static void set_level(LogCategory category, LogLevel level);

        static void add_sink(const spdlog::sink_ptr& sink);
        static void remove_sink(const spdlog::sink_ptr& sink);
    };

    [[nodiscard]] std::string_view to_string(LogCategory category);
} // namespace star

#define STAR_LOG(category, level, ...)                                                                                 \
    do {                                                                                                               \
        if (auto& _star_logger = ::star::Logger::of(category); _star_logger.should_log(level)) {                       \
            _star_logger.log(level, fmt::format(__VA_ARGS__));                                                         \
        }                                                                                                              \
    } while (0)

#define STAR_LOG_TRACE(category, ...) STAR_LOG(category, spdlog::level::trace, __VA_ARGS__)
#define STAR_LOG_DEBUG(category, ...) STAR_LOG(category, spdlog::level::debug, __VA_ARGS__)
#define STAR_LOG_INFO(category, ...) STAR_LOG(category, spdlog::level::info, __VA_ARGS__)
#define STAR_LOG_WARN(category, ...) STAR_LOG(category, spdlog::level::warn, __VA_ARGS__)
#define STAR_LOG_ERROR(category, ...) STAR_LOG(category, spdlog::level::err, __VA_ARGS__)
#define STAR_LOG_CRITICAL(category, ...) STAR_LOG(category, spdlog::level::critical, __VA_ARGS__)
