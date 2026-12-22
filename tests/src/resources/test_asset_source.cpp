#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/project_folder.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/pack/asset_pack_writer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/pack_asset_source.hpp"
#include "star/resources/source/project_asset_source.hpp"
#include "star/scene/entity.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;
using namespace star::resources;

static constexpr const char* MODEL = "Assets/Models/checker.glb";

static nlohmann::json scene_with_model(graphics::Device& device, const std::filesystem::path& root) {
    ResourceManager resources{device};
    resources.set_asset_root(root);
    const auto model = import_gltf(resources, root / MODEL, MODEL);
    REQUIRE(model.valid());

    const scene::Scene scene{"Main"};
    for (const auto& node : model.nodes)
        for (const auto& primitive : node.primitives)
            scene.create_entity("Checker").set<components::MeshRenderer>(
                {.mesh = primitive.mesh, .material = primitive.material});
    return scene::serialize_scene(scene);
}

static void check_model_is_complete(const scene::Scene& scene, ResourceManager& resources) {
    const auto* renderer = scene.find_entity("Checker").raw().try_get<components::MeshRenderer>();
    REQUIRE(renderer);
    const auto* mesh = resources.get_mesh(renderer->mesh);
    REQUIRE(mesh);
    CHECK(mesh->vertices.size() == 24);
    const auto* material = resources.get_material(renderer->material);
    REQUIRE(material);
    const auto* texture = resources.get_texture(material->albedo_texture);
    REQUIRE(texture);
    CHECK(texture->handle.is_valid());
}

TEST_CASE("An imported model is back when the project is reopened", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"reopen"};
    project.add_model("test_textured.glb", MODEL);
    auto document = scene_with_model(device, project.root());

    SECTION("where it was saved") {}

    SECTION("after its file was moved") {
        project.move(MODEL, "Assets/Props/box.glb");
    }

    SECTION("from a scene that only has names") {
        auto& renderer = document["entities"][0]["components"]["MeshRenderer"];
        renderer.erase("MeshUuid");
        renderer.erase("MaterialUuid");
    }

    SECTION("after its meta file was lost") {
        std::filesystem::remove(project.root() / (std::string{MODEL} + ".meta"));
    }

    SECTION("after its meta file was lost, the scene saved and the model moved") {
        std::filesystem::remove(project.root() / (std::string{MODEL} + ".meta"));
        {
            ResourceManager resources{device};
            resources.set_asset_root(project.root());
            scene::Scene scene{"Main"};
            scene::load_scene(scene, document);
            document = scene::serialize_scene(scene);
        }
        project.move(MODEL, "Assets/Props/box.glb");
    }

    ResourceManager resources{device};
    resources.set_asset_root(project.root());
    scene::Scene scene{"Main"};
    scene::load_scene(scene, document);
    check_model_is_complete(scene, resources);
}

TEST_CASE("Two models with the same file name stay apart", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"same_name"};
    project.add_model("test_textured.glb", "Assets/a/model.glb");
    project.add_model("test_cube.glb", "Assets/b/model.glb");

    ResourceManager resources{device};
    resources.set_asset_root(project.root());
    const auto a = import_gltf(resources, project.root() / "Assets/a/model.glb", "Assets/a/model.glb");
    const auto b = import_gltf(resources, project.root() / "Assets/b/model.glb", "Assets/b/model.glb");
    CHECK(a.name == "model.glb");

    const auto first_mesh = [](const ImportedModel& model) {
        for (const auto& node : model.nodes)
            if (!node.primitives.empty())
                return node.primitives.front().mesh;
        return graphics::ResourceHandle<Mesh>{};
    };
    REQUIRE(first_mesh(a).is_valid());
    REQUIRE(first_mesh(b).is_valid());
    CHECK(first_mesh(a) != first_mesh(b));
}

TEST_CASE("Opening another project does not reuse assets of the previous one", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder first{"first"};
    const test::ProjectFolder second{"second"};
    first.add_material("Assets/M.starmat", {{"metallic", 0.25f}});
    second.add_material("Assets/M.starmat", {{"metallic", 0.75f}});

    ResourceManager resources{device};
    resources.set_asset_root(first.root());
    const auto old = resources.get_or_load_material({.name = "Assets/M.starmat"});
    REQUIRE(resources.get_material(old));
    CHECK(resources.get_material(old)->metallic == 0.25f);
    const auto old_uuid = resources.material_uuid(old);

    resources.set_asset_root(second.root());
    CHECK_FALSE(resources.get_material(old));
    CHECK_FALSE(resources.material_by_uuid(old_uuid).is_valid());
    const auto fresh = resources.get_or_load_material({.name = "Assets/M.starmat"});
    REQUIRE(resources.get_material(fresh));
    CHECK(resources.get_material(fresh)->metallic == 0.75f);
    CHECK(resources.get_mesh(resources.cube_mesh()));
    CHECK(resources.get_texture(resources.white_texture()));
}

TEST_CASE("A saved material keeps its identity", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"material_identity"};
    ResourceManager resources{device};
    resources.set_asset_root(project.root());

    const auto handle = resources.create_material("Assets/New.starmat", std::make_unique<Material>());
    const auto uuid = resources.material_uuid(handle);
    REQUIRE(resources.save_material(handle, "Assets/New.starmat"));

    project.move("Assets/New.starmat", "Assets/Moved.starmat");
    resources.set_asset_root(project.root());
    const auto reloaded = resources.get_or_load_material({.uuid = uuid, .name = "Assets/New.starmat"});
    REQUIRE(resources.get_material(reloaded));
    CHECK(resources.material_name(reloaded) == "Assets/Moved.starmat");
}

TEST_CASE("Missing assets give empty handles", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"missing"};
    project.add_model("test_cube.glb", "Assets/cube.glb");
    project.add_text("Assets/broken.starmat", "{ not json");
    project.add_text("Assets/broken.glb", "glTF?");
    project.add_text("Assets/broken.png", "png?");

    ResourceManager resources{device};
    resources.set_asset_root(project.root());
    CHECK_FALSE(resources.get_or_load_mesh({}).is_valid());
    CHECK_FALSE(resources.get_or_load_mesh({.uuid = {5, 5}, .name = "Assets/none.glb#m0_p0"}).is_valid());
    CHECK_FALSE(resources.get_or_load_mesh({.name = "Assets/cube.glb#m9_p9"}).is_valid());
    CHECK_FALSE(resources.get_or_load_mesh({.name = "Assets/broken.glb#m0_p0"}).is_valid());
    CHECK_FALSE(resources.get_or_load_material({.name = "Assets/broken.starmat"}).is_valid());
    CHECK_FALSE(resources.get_or_load_texture({.name = "Assets/broken.png"}, TextureUse::Color).is_valid());
    CHECK_FALSE(resources.get_or_load_texture({.name = "Assets/none.png"}, TextureUse::Data).is_valid());
}

TEST_CASE("An environment is loaded with its mip levels", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"environment"};
    project.add_environment("Assets/sky.hdr");
    ResourceManager resources{device};
    resources.set_asset_root(project.root());

    const auto handle = resources.get_or_load_texture({.name = "Assets/sky.hdr"}, TextureUse::Environment);
    const auto* texture = resources.get_texture(handle);
    REQUIRE(texture);
    CHECK(texture->desc.format == TextureFormat::RGBA32F);
    CHECK(texture->mipmap_count() == 3);
    CHECK(device.last_texture().mip_levels == 3);
    CHECK(device.last_texture().bytes.size() == (4 * 2 + 2 * 1 + 1) * 16);
    CHECK(texture->data.empty());
    CHECK(resources.texture_name(handle) == "Assets/sky.hdr");

    const auto* first = reinterpret_cast<const f32*>(device.last_texture().bytes.data());
    const auto* last = reinterpret_cast<const f32*>(device.last_texture().bytes.data()) + 10 * 4;
    CHECK(first[0] > first[1]);
    CHECK(last[0] == first[0]);
}

TEST_CASE("An environment is found by its identity before its old name", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"replaced"};
    project.add_environment("Assets/sky.hdr");
    const AssetId saved{ensure_asset_uuid(project.root() / "Assets/sky.hdr"), "Assets/sky.hdr"};
    project.move("Assets/sky.hdr", "Assets/old_sky.hdr");
    project.add_environment("Assets/sky.hdr");

    ResourceManager resources{device};
    resources.set_asset_root(project.root());
    const auto replacement = resources.get_or_load_texture({.name = "Assets/sky.hdr"}, TextureUse::Environment);
    const auto original = resources.get_or_load_texture(saved, TextureUse::Environment);

    CHECK(resources.texture_name(replacement) == "Assets/sky.hdr");
    CHECK(resources.texture_name(original) == "Assets/old_sky.hdr");
}

TEST_CASE("Destroying one use of an image keeps the other one reachable", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"uses"};
    project.add_image("Assets/wall.tga");
    ResourceManager resources{device};
    resources.set_asset_root(project.root());

    const auto data = resources.get_or_load_texture({.name = "Assets/wall.tga"}, TextureUse::Data);
    const auto color = resources.get_or_load_texture({.name = "Assets/wall.tga"}, TextureUse::Color);
    REQUIRE(color.is_valid());
    REQUIRE(data != color);
    const auto uuid = resources.texture_uuid(color);

    resources.destroy_texture(data);

    CHECK(resources.texture_by_uuid(uuid) == color);
}

TEST_CASE("A pack serves the same assets as the project folder", "[resources][source]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    const test::ProjectFolder project{"packed"};
    project.add_model("test_textured.glb", MODEL);
    const auto document = scene_with_model(device, project.root());

    const auto file = project.root() / "game.starpak";
    {
        ProjectAssetSource source{project.root()};
        AssetPackWriter writer{file};
        const auto model = parse_gltf(project.root() / MODEL, MODEL);
        for (const auto& mesh : model.meshes) {
            const auto id = source.resolve({.name = mesh.name});
            REQUIRE(id);
            writer.add(AssetKind::Mesh, id->uuid, id->name, encode_mesh(*source.load_mesh(id->name)));
        }
        for (const auto& material : model.materials) {
            const auto id = source.resolve({.name = material.name});
            REQUIRE(id);
            writer.add(AssetKind::Material, id->uuid, id->name,
                       encode_document(*source.load_document(AssetKind::Material, id->name)));
        }
        for (const auto& texture : model.textures) {
            const auto id = source.resolve({.name = texture.name});
            REQUIRE(id);
            writer.add(AssetKind::ColorTexture, id->uuid, id->name,
                       encode_texture(*source.load_texture(id->name, TextureUse::Color)));
        }
        REQUIRE(writer.finish());
    }
    std::filesystem::remove_all(project.root() / "Assets");

    auto pack = AssetPack::open(file);
    REQUIRE(pack.has_value());
    ResourceManager resources{device};
    resources.set_asset_source(std::make_unique<PackAssetSource>(std::move(*pack)));
    scene::Scene scene{"Main"};
    scene::load_scene(scene, document);
    check_model_is_complete(scene, resources);
    CHECK_FALSE(resources.get_or_load_mesh({.name = "Assets/none.glb#m0_p0"}).is_valid());
}
