#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/project_folder.hpp"
#include "star/project/project.hpp"
#include "star/publish/asset_cooker.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/pack_asset_source.hpp"
#include "star/runtime/game.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;

static constexpr const char* MODEL = "Assets/Models/checker.glb";
static constexpr const char* SKY = "Assets/Environments/sky.hdr";

static std::string in_game(const std::string& name) {
    return "Game/" + name;
}

static void save_scene(const project::Project& project, graphics::Device& device) {
    resources::ResourceManager resources{device};
    resources.set_asset_root(project.root());
    scene::Scene scene{"Main"};

    const auto model = resources::import_gltf(resources, project.root() / MODEL, MODEL);
    REQUIRE(model);
    for (const auto& node : model->nodes)
        for (const auto& primitive : node.primitives)
            scene.create_entity("Checker").set<components::MeshRenderer>(
                {.mesh = model->meshes[primitive.mesh], .material = model->materials[primitive.material]});
    scene.create_entity("Ground").set<components::MeshRenderer>(
        {.mesh = resources.plane_mesh(), .material = resources.default_material()});
    scene.render_settings().environment =
        resources.load_texture({.name = SKY}, resources::TextureUse::Environment).value();

    REQUIRE(scene::save_scene(scene, project.resolve(project.default_scene()), resources));
}

static std::size_t count_of(const resources::AssetPack& pack, const resources::AssetKind kind) {
    return static_cast<std::size_t>(std::ranges::count(pack.entries(), kind, &resources::PackEntry::kind));
}

TEST_CASE("A cooked project holds what its first scene uses and nothing else", "[publish][cook]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder folder{"cook"};
    const auto project = *project::Project::create(folder.root(), "Game");
    folder.add_model("test_textured.glb", in_game(MODEL));
    folder.add_model("test_cube.glb", in_game("Assets/Models/unused.glb"));
    folder.add_environment(in_game(SKY));
    save_scene(project, device);

    const auto pack_file = folder.root() / runtime::PACK_FILE;
    std::vector<std::string> cooked;
    const auto report =
        publish::cook_project(project, pack_file, {}, [&cooked](const std::string& name) { cooked.push_back(name); });
    REQUIRE(report.has_value());
    CHECK(report->missing.empty());
    CHECK(cooked.size() == report->asset_count);

    {
        const auto pack = resources::AssetPack::open(pack_file);
        REQUIRE(pack.has_value());
        CHECK(pack->entries().size() == report->asset_count + 1);
        CHECK(count_of(*pack, resources::AssetKind::Scene) == 1);
        CHECK(count_of(*pack, resources::AssetKind::Mesh) == 1);
        CHECK(count_of(*pack, resources::AssetKind::Material) == 1);
        CHECK(count_of(*pack, resources::AssetKind::ColorTexture) == 1);
        CHECK(count_of(*pack, resources::AssetKind::Environment) == 1);
    }

    std::filesystem::remove_all(project.assets_dir());
    auto game = runtime::Game::open(pack_file);
    REQUIRE(game.has_value());
    CHECK(game->title() == "Game");

    resources::ResourceManager resources{device};
    scene::Scene scene{"Playing"};
    REQUIRE(game->load(scene, resources, {}));
    REQUIRE(game->continue_loading(std::chrono::seconds{1}).value_or(false));
    game->start();
    const auto* renderer = scene.find_entity("Checker").get<components::MeshRenderer>();
    REQUIRE(renderer);
    CHECK(resources.get(renderer->mesh));
    const auto* material = resources.get(renderer->material);
    REQUIRE(material);
    CHECK(resources.get(material->albedo_texture));
    CHECK(resources.get(scene.render_settings().environment));
    CHECK(scene.find_entity("Ground").get<components::MeshRenderer>()->mesh == resources.plane_mesh());
}

TEST_CASE("Cooking tells which used assets are missing", "[publish][cook]") {
    const test::ProjectFolder folder{"cook_missing"};
    const auto project = *project::Project::create(folder.root(), "Game");
    folder.add_material(in_game("Assets/Materials/Wall.starmat"), {{"albedo_texture", "Assets/bricks.png"}});
    folder.add_text(
        in_game(project.default_scene()),
        nlohmann::json{
            {"entities",
             {{{"name", "Wall"},
               {"components",
                {{"MeshRenderer", {{"Mesh", "Assets/wall.glb#m0_p0"}, {"Material", "Assets/Materials/Wall.starmat"}}}}},
               {"children",
                {{{"name", "Again"}, {"components", {{"MeshRenderer", {{"Mesh", "Assets/wall.glb#m0_p0"}}}}}}}}}}}}
            .dump());

    const auto report = publish::cook_project(project, folder.root() / runtime::PACK_FILE);

    REQUIRE(report.has_value());
    CHECK(report->missing == std::vector<std::string>{"Assets/bricks.png", "Assets/wall.glb#m0_p0"});
}

TEST_CASE("Assets that a scene only knows by identity are cooked", "[publish][cook]") {
    const test::ProjectFolder folder{"cook_identity"};
    const auto project = *project::Project::create(folder.root(), "Game");
    const auto wall = folder.add_material(in_game("Assets/Materials/Wall.starmat"), nlohmann::json::object());
    const auto uuid = resources::ensure_asset_uuid(wall).to_string();
    const nlohmann::json renderer{{"Mesh", 5}, {"MaterialUuid", uuid}};
    folder.add_text(
        in_game(project.default_scene()),
        nlohmann::json{{"entities", {{{"name", "Wall"}, {"components", {{"MeshRenderer", renderer}}}}}}}.dump());

    const auto pack_file = folder.root() / runtime::PACK_FILE;
    const auto report = publish::cook_project(project, pack_file);

    REQUIRE(report.has_value());
    CHECK(report->missing.empty());
    const auto pack = resources::AssetPack::open(pack_file);
    REQUIRE(pack.has_value());
    CHECK(pack->find(resources::AssetKind::Material, "Assets/Materials/Wall.starmat"));
}

TEST_CASE("A project without a saved first scene cannot be cooked", "[publish][cook]") {
    const test::ProjectFolder folder{"cook_no_scene"};
    const auto project = *project::Project::create(folder.root(), "Game");
    const auto pack_file = folder.root() / runtime::PACK_FILE;

    CHECK(publish::cook_project(project, pack_file).error() == publish::CookError::SceneMissing);
    CHECK_FALSE(std::filesystem::exists(pack_file));
}

TEST_CASE("Cooking reports a pack that cannot be written", "[publish][cook]") {
    const test::ProjectFolder folder{"cook_unwritable"};
    const auto project = *project::Project::create(folder.root(), "Game");
    folder.add_text(in_game(project.default_scene()), R"({"entities": []})");

    CHECK(publish::cook_project(project, folder.root() / "nowhere" / "game.starpak").error() ==
          publish::CookError::WriteFailed);
}

TEST_CASE("The screens of the game travel with it", "[publish][cook][ui]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder folder{"cook_ui"};
    const auto project = *project::Project::create(folder.root(), "Game");
    folder.add_model("test_textured.glb", in_game(MODEL));
    folder.add_environment(in_game(SKY));
    save_scene(project, device);
    folder.add_text(in_game("Assets/UI/Hud.rml"), "<rml/>");
    folder.add_text(in_game("Assets/UI/fonts/Title.ttf"), "font");
    folder.add_text(in_game("Assets/Notes.rml"), "not a screen");

    const auto pack_file = folder.root() / runtime::PACK_FILE;
    REQUIRE(publish::cook_project(project, pack_file));

    resources::PackAssetSource source{resources::AssetPack::open(pack_file).value()};
    const auto hud = source.read_file("Assets/UI/Hud.rml");
    REQUIRE(hud);
    CHECK(std::string{hud->begin(), hud->end()} == "<rml/>");
    CHECK(source.read_file("Assets/UI/fonts/Title.ttf"));
    CHECK(source.read_file("Assets/Notes.rml").error() == resources::AssetError::NotFound);
}
