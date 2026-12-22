#include <algorithm>
#include <memory>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/presets.hpp"
#include "helpers/scene_fixture.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/scene/scene.hpp"

using namespace star;
using namespace star::editor;

static const Preset& preset_named(const std::string& name) {
    for (const auto& group : preset_groups())
        if (const auto it = std::ranges::find(group.presets, name, &Preset::name); it != group.presets.end())
            return *it;
    FAIL("There is no preset called " + name);
    return preset_groups().front().presets.front();
}

static ecs::Entity create(scene::Scene& scene, const resources::ResourceManager& resources, const Preset& preset) {
    auto& world = scene.world();
    CreateEntityCommand command{world, preset.name, scene.root(), "", preset.components({world, resources})};
    command.execute();
    return command.created();
}

TEST_CASE_METHOD(test::ResourcesFixture, "Every preset can be created", "[editor][presets]") {
    scene::Scene scene("Presets");
    for (const auto& group : preset_groups())
        for (const auto& preset : group.presets) {
            INFO(preset.name);
            const auto entity = create(scene, resources, preset);
            CHECK(entity.is_valid());
            CHECK(entity.has<components::Transform>() == preset.is_placed);
        }
    CHECK(scene.find_entity("Crate").has<components::MeshRenderer>());
}

TEST_CASE_METHOD(test::ResourcesFixture, "Only the first camera becomes the primary one", "[editor][presets]") {
    scene::Scene scene("Presets");
    const auto& camera = preset_named("Camera");
    CHECK(create(scene, resources, camera).has<components::PrimaryCamera>());
    CHECK_FALSE(create(scene, resources, camera).has<components::PrimaryCamera>());
}

TEST_CASE("A sky preset creates a sky once and then changes it", "[editor][presets]") {
    scene::Scene scene("Sky");
    auto& world = scene.world();
    const auto& skies = sky_presets();
    const auto first = apply_sky(world, scene.root(), skies.front());
    first->execute();
    const auto sun = scene.find_entity("Sun");
    REQUIRE(sun.is_valid());
    CHECK(ecs::world_forward(sun).y == Catch::Approx(-std::sin(radians(skies.front().height))));

    const auto night = std::ranges::find(skies, "Night", &SkyPreset::name);
    const auto second = apply_sky(world, scene.root(), *night);
    second->execute();
    CHECK(world.count<components::Atmosphere>() == 1);
    CHECK(world.count<components::Light>() == 1);
    CHECK(ecs::world_forward(sun).y > 0.0f);

    second->undo();
    CHECK(ecs::world_forward(sun).y < 0.0f);
}

TEST_CASE("A duplicate copies the whole branch and leaves the original alone", "[editor][commands]") {
    scene::Scene scene("Branch");
    auto& world = scene.world();
    const auto car = scene.create_entity("Car").set<components::Transform>({.position = {1.0f, 2.0f, 3.0f}});
    scene.create_entity("Eye")
        .set<components::Transform>({})
        .set<components::Camera>({})
        .add<components::PrimaryCamera>()
        .child_of(car);

    DuplicateEntityCommand command{world, car, "Duplicate Car"};
    command.execute();
    const auto copy = command.created();
    REQUIRE(copy.is_valid());
    CHECK(copy.id() != car.id());
    CHECK(copy.parent() == car.parent());
    CHECK(copy.get<components::Transform>()->position.z == 3.0f);
    REQUIRE(copy.children().size() == 1);
    CHECK(copy.children().front().has<components::Camera>());
    CHECK_FALSE(copy.children().front().has<components::PrimaryCamera>());
    CHECK(car.children().size() == 1);

    command.undo();
    CHECK_FALSE(command.created().is_valid());
    command.execute();
    CHECK(command.created().children().size() == 1);
}
