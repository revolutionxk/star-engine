#include <string>

#include <catch2/catch_test_macros.hpp>

#include "star/resources/assets.hpp"

using namespace star;
using namespace star::resources;

TEST_CASE("An added asset is found by handle, name and uuid", "[resources][assets]") {
    Assets<std::string> assets;
    const AssetId id{.uuid = {1, 2}, .name = "Assets/a.png"};

    const auto handle = assets.add(id, "pixels");

    REQUIRE(assets.get(handle));
    CHECK(*assets.get(handle) == "pixels");
    CHECK(assets.find("Assets/a.png") == handle);
    CHECK(assets.find(UUID{1, 2}) == handle);
    CHECK(assets.id_of(handle).name == "Assets/a.png");
    CHECK(assets.id_of(handle).uuid == UUID{1, 2});
    CHECK_FALSE(assets.find("Assets/b.png").is_valid());
    CHECK_FALSE(assets.find(UUID{}).is_valid());
}

TEST_CASE("Adding a name twice keeps the first asset", "[resources][assets]") {
    Assets<int> assets;
    const auto first = assets.add({.name = "one"}, 1);
    CHECK(assets.add({.name = "one"}, 2) == first);
    CHECK(*assets.get(first) == 1);
    CHECK(assets.all().size() == 1);
}

TEST_CASE("A handle stops working once its asset is removed", "[resources][assets]") {
    Assets<int> assets;
    const auto old = assets.add({.uuid = {1, 1}, .name = "old"}, 1);

    CHECK(assets.remove(old) == 1);
    const auto fresh = assets.add({.name = "fresh"}, 2);

    CHECK(fresh.id == old.id);
    CHECK(fresh.generation != old.generation);
    CHECK_FALSE(assets.get(old));
    CHECK_FALSE(assets.remove(old).has_value());
    CHECK_FALSE(assets.find("old").is_valid());
    CHECK_FALSE(assets.find(UUID{1, 1}).is_valid());
    CHECK(assets.id_of(old).is_empty());
    CHECK(*assets.get(fresh) == 2);
}

TEST_CASE("Variants of one file live side by side", "[resources][assets]") {
    Assets<int> assets;
    const AssetId id{.uuid = {3, 4}, .name = "wall.png"};
    const auto color = assets.add(id, 1);
    const auto data = assets.add(id, 2, "data");

    REQUIRE(color != data);
    CHECK(assets.find("wall.png", "data") == data);
    CHECK(assets.find(UUID{3, 4}, "data") == data);
    CHECK(assets.id_of(data).name == "wall.png");
    CHECK(assets.id_of(data).uuid == UUID{3, 4});

    assets.remove(data);
    CHECK(assets.find(UUID{3, 4}) == color);
}

TEST_CASE("Pointers to assets survive adding more of them", "[resources][assets]") {
    Assets<int> assets;
    const auto* first = assets.get(assets.add({.name = "0"}, 7));
    for (int i = 1; i < 500; ++i)
        assets.add({.name = std::to_string(i)}, i);
    CHECK(*first == 7);
}
