#include <catch2/catch_test_macros.hpp>

#include "core/selection.hpp"
#include "star/ecs/world.hpp"

using namespace star;

TEST_CASE("Only one thing is selected at a time", "[editor][selection]") {
    ecs::World world;
    const auto crate = world.create("Crate");
    editor::Selection selection;
    CHECK_FALSE(selection.entity());
    CHECK(selection.asset() == nullptr);

    selection.select(crate);
    CHECK(selection.entity() == crate);
    CHECK(selection.asset() == nullptr);

    selection.select_asset("Assets/Gold.starmat");
    CHECK_FALSE(selection.entity());
    REQUIRE(selection.asset());
    CHECK(*selection.asset() == "Assets/Gold.starmat");

    selection.clear();
    CHECK(selection.asset() == nullptr);
}

TEST_CASE("A deleted entity is not selected any more, until undo brings it back", "[editor][selection]") {
    ecs::World world;
    const auto crate = world.create("Crate");
    editor::Selection selection;
    selection.select(crate);

    crate.destroy();
    CHECK_FALSE(selection.entity());

    world.revive(crate.id());
    CHECK(selection.entity() == crate);
}
