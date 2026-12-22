#include <memory>
#include <string>

#include <spdlog/sinks/ringbuffer_sink.h>

#include <catch2/catch_test_macros.hpp>

#include "star/core/logger.hpp"

using namespace star;

TEST_CASE("A sink added to the logger receives every category until it is removed", "[core][logger]") {
    const auto sink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(8);
    sink->set_pattern("%n:%v");

    Logger::add_sink(sink);
    STAR_LOG_INFO(LogCategory::Scene, "loaded {}", 3);
    STAR_LOG_ERROR(LogCategory::Resources, "missing");
    Logger::remove_sink(sink);
    STAR_LOG_ERROR(LogCategory::Resources, "late");

    const auto lines = sink->last_formatted();
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].starts_with("SCENE:loaded 3"));
    CHECK(lines[1].starts_with("RESOURCE:missing"));
}

TEST_CASE("A silenced category does not evaluate its message", "[core][logger]") {
    int evaluated = 0;
    Logger::set_level(LogCategory::Network, LogLevel::Off);
    STAR_LOG_ERROR(LogCategory::Network, "{}", ++evaluated);
    Logger::set_level(LogCategory::Network, LogLevel::Trace);
    CHECK(evaluated == 0);
}

TEST_CASE("Every log category has a name", "[core][logger]") {
    for (u8 i = 0; i < static_cast<u8>(LogCategory::Count); ++i)
        CHECK(to_string(static_cast<LogCategory>(i)) != "UNKNOWN");
}
