#include <catch2/catch_test_macros.hpp>

#include "core/commands/entity_commands.hpp"
#include "core/entity_presets.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_render_extractor.hpp"

using namespace star;
using namespace star::editor;

static flecs::entity create_camera(scene::Scene& scene) {
    const auto& world = scene.world().native();
    CreateEntityCommand command{world, "Camera", scene.root(), "Create Camera", camera_components(world)};
    command.execute();
    return world.entity(command.created_id());
}

TEST_CASE("The first camera created in a scene drives the game view", "[editor][presets]") {
    scene::Scene scene("Presets");
    const auto camera = create_camera(scene);
    camera.set<components::Transform>({.position = {0.0f, 3.0f, 0.0f}});

    const scene::SceneRenderExtractor extractor;
    rendering::RenderScene extracted;
    extractor.extract(scene, extracted);

    REQUIRE(extracted.primary_camera.has_value());
    REQUIRE(extracted.primary_camera->position.y == 3.0f);
}

TEST_CASE("Another camera leaves the primary one in charge", "[editor][presets]") {
    scene::Scene scene("Presets");
    scene.create_entity("Main")
        .set<components::Transform>({})
        .set<components::Camera>({})
        .add<components::PrimaryCamera>();

    const auto camera = create_camera(scene);

    REQUIRE(camera.has<components::Camera>());
    REQUIRE_FALSE(camera.has<components::PrimaryCamera>());
}
