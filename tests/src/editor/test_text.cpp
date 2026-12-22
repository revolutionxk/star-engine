#include <catch2/catch_test_macros.hpp>

#include "core/text.hpp"

using namespace star;

TEST_CASE("Text is found whatever its case", "[editor][text]") {
    CHECK(lowercase("Main Camera") == "main camera");
    CHECK(contains_ignoring_case("Main Camera", "CAM"));
    CHECK(contains_ignoring_case("Main Camera", ""));
    CHECK_FALSE(contains_ignoring_case("Main Camera", "light"));
}

TEST_CASE("Search ranks beginnings above words above fragments", "[editor][text]") {
    CHECK(editor::match_score("Sphere", "sph") > editor::match_score("Blue sphere", "sph"));
    CHECK(editor::match_score("Blue sphere", "sph") > editor::match_score("MetalSphere", "sph"));
    CHECK(editor::match_score("MetalSphere", "sph") > editor::match_score("Save the photo", "sph"));
    CHECK(editor::match_score("Save the photo", "sph") >= 0);
    CHECK(editor::match_score("Cube", "sph") < 0);
}
