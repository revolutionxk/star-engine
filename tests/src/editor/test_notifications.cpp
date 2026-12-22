#include <catch2/catch_test_macros.hpp>

#include "core/notifications.hpp"

using namespace star;
using editor::Severity;

TEST_CASE("Information goes away on its own and problems stay", "[editor][notifications]") {
    editor::Notifications notifications;
    notifications.info("Scene saved");
    notifications.error("The scene was not saved", "The disk is full");
    REQUIRE(notifications.visible().size() == 2);

    notifications.update(60.0f);
    REQUIRE(notifications.visible().size() == 1);
    CHECK(notifications.visible().front().severity == Severity::Error);
    CHECK(notifications.visible().front().details == std::vector<std::string>{"The disk is full"});

    notifications.dismiss(999);
    CHECK(notifications.visible().size() == 1);
    notifications.dismiss(notifications.visible().front().id);
    CHECK(notifications.visible().empty());
}

TEST_CASE("The newest notifications push out the oldest", "[editor][notifications]") {
    editor::Notifications notifications;
    for (int i = 0; i < 8; ++i)
        notifications.warn("Problem " + std::to_string(i), {});

    REQUIRE(notifications.visible().size() == 5);
    CHECK(notifications.visible().front().title == "Problem 3");
    CHECK(notifications.visible().back().title == "Problem 7");
}
