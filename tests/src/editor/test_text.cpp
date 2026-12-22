#include <catch2/catch_test_macros.hpp>

#include "core/text.hpp"

using namespace star::editor;

TEST_CASE("Text is found whatever its case", "[editor][text]") {
    CHECK(lowercase("Main Camera") == "main camera");
    CHECK(contains_ignoring_case("Main Camera", "CAM"));
    CHECK_FALSE(contains_ignoring_case("Main Camera", "light"));
}

TEST_CASE("Search ranks beginnings above words above fragments", "[editor][text]") {
    CHECK(match_score("Sphere", "sph") > match_score("Blue sphere", "sph"));
    CHECK(match_score("Blue sphere", "sph") > match_score("MetalSphere", "sph"));
    CHECK(match_score("MetalSphere", "sph") > match_score("Save the photo", "sph"));
    CHECK(match_score("Save the photo", "sph") >= 0);
    CHECK(match_score("Cube", "sph") < 0);
}
