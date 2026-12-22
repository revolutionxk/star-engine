#include <catch2/catch_test_macros.hpp>

#include "core/selection.hpp"
#include "star/ecs/world.hpp"

using namespace star;

TEST_CASE("Only one thing is selected at a time", "[editor][selection]") {
    ecs::World world;
    const auto crate = world.create("Crate");
    editor::Selection selection;
    CHECK_FALSE(selection.entity());
    CHECK(selection.material() == nullptr);

    selection.select(crate);
    CHECK(selection.entity() == crate);
    CHECK(selection.material() == nullptr);

    selection.select_material("Assets/Gold.starmat");
    CHECK_FALSE(selection.entity());
    REQUIRE(selection.material());
    CHECK(*selection.material() == "Assets/Gold.starmat");

    selection.clear();
    CHECK(selection.material() == nullptr);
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
