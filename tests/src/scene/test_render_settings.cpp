#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/project_folder.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_render_extractor.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;

static constexpr const char* SKY = "Assets/Environments/sky.hdr";

TEST_CASE("A scene is saved with its render settings", "[scene][render_settings]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"render_settings"};
    project.add_environment(SKY);

    nlohmann::json document;
    {
        resources::ResourceManager resources{device};
        resources.set_asset_root(project.root());
        scene::Scene scene{"Saved"};
        auto& settings = scene.render_settings();
        settings.post.exposure = 2.5f;
        settings.post.tonemap = rendering::Tonemap::Gt7;
        settings.post.taa_enabled = false;
        settings.shadows.cascade_count = 2;
        settings.shadows.visualize_cascades = true;
        settings.environment = resources.load_texture({.name = SKY}, resources::TextureUse::Environment).value();
        settings.environment_intensity = 0.25f;
        document = scene::serialize_scene(scene, resources);
    }

    project.move(SKY, "Assets/night.hdr");
    resources::ResourceManager resources{device};
    resources.set_asset_root(project.root());
    scene::Scene scene{"Loaded"};
    REQUIRE(scene::deserialize_scene(scene, document, resources));

    const auto& settings = scene.render_settings();
    CHECK(settings.post.exposure == 2.5f);
    CHECK(settings.post.tonemap == rendering::Tonemap::Gt7);
    CHECK_FALSE(settings.post.taa_enabled);
    CHECK(settings.shadows.cascade_count == 2);
    CHECK_FALSE(settings.shadows.visualize_cascades);
    CHECK(resources.id_of(settings.environment).name == "Assets/night.hdr");
    CHECK(settings.environment_intensity == 0.25f);
}

TEST_CASE("Loading a scene without render settings restores the defaults", "[scene][render_settings]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    scene::Scene scene{"Plain"};
    scene.render_settings().post.exposure = 4.0f;
    scene.render_settings().environment_intensity = 3.0f;

    REQUIRE(scene::deserialize_scene(scene, nlohmann::json::object(), resources));

    CHECK(scene.render_settings().post.exposure == 1.0f);
    CHECK(scene.render_settings().environment_intensity == 1.0f);
}

TEST_CASE("The renderer receives the settings of the scene it draws", "[scene][render_settings]") {
    scene::Scene scene{"Drawn"};
    scene.render_settings().post.exposure = 4.0f;

    rendering::RenderScene drawn;
    scene::SceneRenderExtractor{}.extract(scene, drawn);

    CHECK(drawn.settings.post.exposure == 4.0f);
}

TEST_CASE("The environment is dropped once its texture is gone", "[scene][render_settings]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"environment_gone"};
    project.add_environment(SKY);
    resources::ResourceManager resources{device};
    resources.set_asset_root(project.root());
    rendering::RenderSystem system{device, resources};
    const auto sky = resources.load_texture({.name = SKY}, resources::TextureUse::Environment).value();

    system.set_environment(sky, 0.5f);
    CHECK(system.environment().map.is_valid());
    CHECK(system.environment().width == 4);
    CHECK(system.environment().max_mip == 2.0f);
    CHECK(system.environment().intensity == 0.5f);

    resources.set_asset_root(project.root());
    system.set_environment(sky, 0.5f);
    CHECK_FALSE(system.environment().map.is_valid());
}
