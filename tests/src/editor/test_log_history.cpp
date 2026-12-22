#include <thread>

#include <catch2/catch_test_macros.hpp>

#include "core/log_history.hpp"

using namespace star;
using editor::LogHistory;
using editor::Severity;

TEST_CASE("A log history keeps only the newest messages", "[editor][log]") {
    constexpr std::size_t EXTRA = 100;
    LogHistory history;
    std::thread writer{[&history] {
        for (std::size_t i = 0; i < LogHistory::MAX_MESSAGES + EXTRA; ++i)
            history.write({.text = "Message " + std::to_string(i)});
    }};
    writer.join();

    CHECK(history.receive());
    REQUIRE(history.messages().size() == LogHistory::MAX_MESSAGES);
    CHECK(history.messages().front()->text == "Message 100");

    history.write({.text = "One more"});
    CHECK(history.receive());
    CHECK(history.messages().size() == LogHistory::MAX_MESSAGES);
    CHECK(history.messages().back()->text == "One more");
    CHECK_FALSE(history.receive());
}

TEST_CASE("A log history counts a message that repeats, within a frame and across frames", "[editor][log]") {
    LogHistory history;
    for (int i = 0; i < 3; ++i)
        history.write({.from = "GAME", .text = "Broken", .severity = Severity::Error});
    CHECK(history.receive());
    history.write({.from = "GAME", .text = "Broken", .severity = Severity::Error});
    history.write({.from = "PHYSICS", .text = "Broken", .severity = Severity::Error});
    CHECK(history.receive());

    REQUIRE(history.messages().size() == 2);
    CHECK(history.messages().front()->times == 4);
    CHECK(history.errors() == 5);
}

TEST_CASE("A log history cuts a huge message between characters", "[editor][log]") {
    LogHistory history;
    std::string text(LogHistory::MAX_LENGTH - 1, 'a');
    for (int i = 0; i < 100; ++i)
        text += "\u00e7";
    history.write({.text = text});
    CHECK(history.receive());
    CHECK(history.messages().front()->text == std::string(LogHistory::MAX_LENGTH - 1, 'a') + "\u2026");
}
