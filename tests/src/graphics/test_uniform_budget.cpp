#include <catch2/catch_test_macros.hpp>

#include "graphics/bgfx/uniform_budget.hpp"

using namespace star;
using graphics::UniformBudget;

TEST_CASE("A frame accepts draws until its uniform space is spent", "[graphics][uniforms]") {
    UniformBudget budget{1000};
    budget.set_cost(7, 400);

    CHECK(budget.has_room_for(7));
    budget.spend(7);
    CHECK(budget.has_room_for(7));
    budget.spend(7);
    CHECK_FALSE(budget.has_room_for(7));
}

TEST_CASE("A cheap shader still fits after an expensive one stops fitting", "[graphics][uniforms]") {
    UniformBudget budget{1000};
    budget.set_cost(1, 900);
    budget.set_cost(2, 64);
    budget.spend(1);

    CHECK_FALSE(budget.has_room_for(1));
    CHECK(budget.has_room_for(2));
}

TEST_CASE("The next frame starts with all of its uniform space", "[graphics][uniforms]") {
    UniformBudget budget{1000};
    budget.set_cost(7, 1000);
    budget.spend(7);
    REQUIRE_FALSE(budget.has_room_for(7));

    CHECK(budget.next_frame() == 1);
    CHECK(budget.has_room_for(7));
    CHECK(budget.next_frame() == 0);
}

TEST_CASE("A shader costs what its compiled uniform block takes", "[graphics][uniforms]") {
    CHECK(graphics::uniform_block_size({0x56, 0x53, 0x48, 0x50, 0x01}) == 0x0150);
    CHECK(graphics::uniform_block_size({}) == 0);
}
