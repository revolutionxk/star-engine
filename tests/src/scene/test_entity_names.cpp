#include <algorithm>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;

static std::vector<std::string> child_names(const ecs::Entity& parent) {
    std::vector<std::string> names;
    for (const auto& child : parent.children())
        names.emplace_back(child.name());
    std::ranges::sort(names);
    return names;
}

TEST_CASE("create_entity numbers entities that repeat a name", "[scene][names]") {
    scene::Scene scene("Names");

    const auto first = scene.create_entity("Bullet");
    const auto second = scene.create_entity("Bullet");
    const auto third = scene.create_entity("Bullet");

    CHECK(first != second);
    CHECK(second != third);
    CHECK(child_names(scene.root()) == std::vector<std::string>{"Bullet", "Bullet (1)", "Bullet (2)"});
}

TEST_CASE("create_entity keeps numbering unique across many repeats", "[scene][names]") {
    scene::Scene scene("Swarm");

    for (int i = 0; i < 500; ++i)
        (void)scene.create_entity("Bullet");

    auto names = child_names(scene.root());
    REQUIRE(names.size() == 500);
    CHECK(std::ranges::adjacent_find(names) == names.end());
}

TEST_CASE("create_entity takes a name literally", "[scene][names]") {
    scene::Scene scene("Literal");

    const auto wheel = scene.create_entity("Wheel::Front");
    CHECK(wheel.name() == "Wheel::Front");
    CHECK(scene.find_entity("Wheel::Front") == wheel);

    const auto reserved = scene.create_entity("flecs");
    CHECK(child_names(reserved).empty());
    CHECK(scene.find_entity("flecs") == reserved);
}

TEST_CASE("create_entity with a parent leaves names in other scopes alone", "[scene][names]") {
    scene::Scene scene("Scoped");

    const auto root_mesh = scene.create_entity("Mesh");
    const auto car = scene.create_entity("Car");
    const auto car_mesh = scene.create_entity("Mesh", car);

    CHECK(root_mesh.name() == "Mesh");
    CHECK(car_mesh.name() == "Mesh");
    CHECK(child_names(car) == std::vector<std::string>{"Mesh"});
}

TEST_CASE("child_of renames an entity that clashes in its new parent", "[scene][names]") {
    scene::Scene scene("Reparent");

    const auto car = scene.create_entity("Car");
    (void)scene.create_entity("Mesh", car);
    auto stray = scene.create_entity("Mesh");
    stray.child_of(car);

    CHECK(child_names(car) == std::vector<std::string>{"Mesh", "Mesh (1)"});
    CHECK(child_names(scene.root()) == std::vector<std::string>{"Car"});
}

TEST_CASE("create_entity spawns distinct entities from inside a system", "[scene][names]") {
    struct Gun {};

    scene::Scene scene("Spawner");
    scene.create_entity("Left").add<Gun>();
    scene.create_entity("Right").add<Gun>();

    int frame = 0;
    scene.world().native().system<>().with<Gun>().each([&](flecs::iter&, size_t) {
        if (frame == 0)
            (void)scene.create_entity("Bullet");
    });

    scene.update(0.016f);
    ++frame;
    scene.update(0.016f);

    CHECK(child_names(scene.root()).size() == 4);
}

TEST_CASE("load_scene keeps a child that shares its name with a root entity", "[scene][serialize]") {
    const auto document = nlohmann::json::parse(R"({"entities": [
        {"name": "Mesh", "components": {}},
        {"name": "Car", "components": {}, "children": [{"name": "Mesh", "components": {}}]}
    ]})");

    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    scene::Scene scene("Clash");
    REQUIRE(scene::deserialize_scene(scene, document, resources));

    CHECK(child_names(scene.root()) == std::vector<std::string>{"Car", "Mesh"});
    CHECK(child_names(scene.find_entity("Car")) == std::vector<std::string>{"Mesh"});
}
