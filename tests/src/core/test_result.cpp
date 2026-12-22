#include <catch2/catch_test_macros.hpp>

#include "star/core/result.hpp"

using namespace star;

namespace {
    enum class DoorError {
        Locked,
        Missing
    };

    std::string_view describe(const DoorError error) {
        return error == DoorError::Locked ? "the door is locked" : "there is no door";
    }

    Result<int, DoorError> open_door(const bool locked) {
        if (locked)
            return fail(DoorError::Locked, "kitchen", "no key");
        return 7;
    }
} // namespace

TEST_CASE("A result carries either the value or a typed error", "[core][result]") {
    CHECK(open_door(false) == 7);

    const auto failed = open_door(true);
    REQUIRE_FALSE(failed);
    CHECK(failed.error() == DoorError::Locked);
    CHECK_FALSE(failed.error() == DoorError::Missing);
}

TEST_CASE("An error is described with its subject and its cause", "[core][result]") {
    CHECK(describe(open_door(true).error()) == "kitchen: the door is locked (no key)");
    CHECK(describe(Error{DoorError::Missing}) == "there is no door");
}
