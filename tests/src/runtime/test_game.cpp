#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/project_folder.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/pack/asset_pack_writer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/runtime/game.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;

static constexpr const char* MAIN_SCENE = "Assets/Scenes/Main.starscene";

static void write_pack(const std::filesystem::path& file, const std::optional<nlohmann::json>& manifest,
                       const std::optional<nlohmann::json>& scene) {
    resources::AssetPackWriter writer{file};
    if (manifest)
        writer.add(resources::AssetKind::Project, {}, runtime::MANIFEST_NAME, resources::encode_document(*manifest));
    if (scene)
        writer.add(resources::AssetKind::Scene, {}, MAIN_SCENE, resources::encode_document(*scene));
    REQUIRE(writer.finish());
}

static std::optional<resources::PackError> error_of(const Result<runtime::Game, resources::PackError>& game) {
    return game ? std::nullopt : std::optional{game.error().code};
}

static nlohmann::json scene_with_falling_box() {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const resources::ResourceManager resources{device};
    scene::Scene scene{"Main"};
    scene.create_entity("Box")
        .set<components::Transform>({.position = {0.0f, 10.0f, 0.0f}})
        .set<components::RigidBody>({.motion = physics::MotionType::Dynamic})
        .set<components::Collider>({.shape = physics::ColliderShape::Box, .half_extents = {0.5f, 0.5f, 0.5f}});
    return scene::serialize_scene(scene, resources);
}

TEST_CASE("A game starts from its pack and runs its physics", "[runtime]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    const test::ProjectFolder folder{"game"};
    const auto file = folder.root() / runtime::PACK_FILE;
    write_pack(file, runtime::to_json(runtime::GameManifest{.title = "Falling", .default_scene = MAIN_SCENE}),
               scene_with_falling_box());

    auto game = runtime::Game::open(file);
    REQUIRE(game.has_value());
    CHECK(game->title() == "Falling");

    scene::Scene scene{"Game"};
    REQUIRE(game->start(scene, resources, {}));
    game->simulation().update(0.0f, 1.0f);
    for (int i = 0; i < 30; ++i)
        game->simulation().fixed_update(1.0f / 60.0f);

    CHECK(scene.find_entity("Box").get<components::Transform>()->position.y < 9.5f);
}

TEST_CASE("A game without a usable pack is refused", "[runtime]") {
    const test::ProjectFolder folder{"game_refused"};
    const auto file = folder.root() / runtime::PACK_FILE;

    SECTION("no file") {
        CHECK(error_of(runtime::Game::open(file)) == resources::PackError::NotFound);
    }

    SECTION("no manifest") {
        write_pack(file, std::nullopt, scene_with_falling_box());
        CHECK(error_of(runtime::Game::open(file)) == resources::PackError::Corrupt);
    }

    SECTION("a manifest without a scene") {
        write_pack(file, nlohmann::json{{"title", "Broken"}}, scene_with_falling_box());
        CHECK(error_of(runtime::Game::open(file)) == resources::PackError::Corrupt);
    }
}

TEST_CASE("A game whose first scene is missing does not start", "[runtime]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    const test::ProjectFolder folder{"game_no_scene"};
    const auto file = folder.root() / runtime::PACK_FILE;
    write_pack(file, runtime::to_json(runtime::GameManifest{.title = "Empty", .default_scene = MAIN_SCENE}),
               std::nullopt);

    auto game = runtime::Game::open(file);
    REQUIRE(game.has_value());
    scene::Scene scene{"Game"};
    REQUIRE(game->start(scene, resources, {}));
    CHECK_FALSE(game->simulation().has_failed());
    game->simulation().update(0.0f, 1.0f);
    CHECK(game->simulation().has_failed());
}
