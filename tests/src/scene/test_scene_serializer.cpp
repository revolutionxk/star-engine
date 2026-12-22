#include <algorithm>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "helpers/project_folder.hpp"
#include "helpers/scene_fixture.hpp"
#include "star/core/file.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;

TEST_CASE_METHOD(test::ResourcesFixture, "serialize_scene / load_scene round-trips entities, transforms and tags",
                 "[scene][serialize]") {
    scene::Scene scene("SerializerTestScene");

    scene.create_entity("Cube")
        .set<components::Transform>({.position = Vector3{1.0f, 2.0f, 3.0f}})
        .add<components::PrimaryCamera>();
    scene.create_entity("Sphere").set<components::Transform>({.position = Vector3{-5.0f, 0.0f, 0.0f}});

    const nlohmann::json snapshot = scene::serialize_scene(scene, resources);

    scene.find_entity("Cube").get_mut<components::Transform>()->position = Vector3{99.0f, 99.0f, 99.0f};

    REQUIRE(scene::deserialize_scene(scene, snapshot, resources));

    const auto cube = scene.find_entity("Cube");
    REQUIRE(cube.is_valid());
    REQUIRE(cube.get<components::Transform>()->position.x == Catch::Approx(1.0f));
    REQUIRE(cube.get<components::Transform>()->position.y == Catch::Approx(2.0f));
    REQUIRE(cube.has<components::PrimaryCamera>());

    const auto sphere = scene.find_entity("Sphere");
    REQUIRE(sphere.is_valid());
    REQUIRE(sphere.get<components::Transform>()->position.x == Catch::Approx(-5.0f));
}

TEST_CASE_METHOD(test::ResourcesFixture, "serialize_scene preserves parent/child hierarchy", "[scene][serialize]") {
    scene::Scene scene("Tree");

    auto parent = scene.create_entity("Parent");
    parent.set<components::Transform>({.position = Vector3{5.0f, 0.0f, 0.0f}});
    auto child = scene.create_entity("Child");
    child.set<components::Transform>({.position = Vector3{1.0f, 0.0f, 0.0f}});
    child.child_of(parent);

    const nlohmann::json document = scene::serialize_scene(scene, resources);

    REQUIRE(document["entities"].size() == 1);
    REQUIRE(document["entities"][0]["name"] == "Parent");
    REQUIRE(document["entities"][0].contains("children"));
    REQUIRE(document["entities"][0]["children"].size() == 1);
    CHECK(document["entities"][0]["children"][0]["name"] == "Child");

    scene::Scene reloaded("TreeReloaded");
    REQUIRE(scene::deserialize_scene(reloaded, document, resources));
    const nlohmann::json round_tripped = scene::serialize_scene(reloaded, resources);

    CHECK(round_tripped["entities"] == document["entities"]);
}

TEST_CASE_METHOD(test::ResourcesFixture, "serialize_scene / load_scene round-trips material instance overrides",
                 "[scene][serialize]") {
    scene::Scene scene("Overrides");

    Matrix4 uv_transform;
    uv_transform.m[12] = 0.25f;

    components::MaterialInstance instance;
    instance.parameters = {
        {.name = "u_float", .value = 0.5f},
        {.name = "u_vec2", .value = Vector2{1.0f, 2.0f}},
        {.name = "u_vec3", .value = Vector3{1.0f, 2.0f, 3.0f}},
        {.name = "u_baseColor", .value = Vector4{1.0f, 0.25f, 0.5f, 1.0f}, .texture_stage = 2},
        {.name = "u_uv", .value = uv_transform},
    };
    scene.create_entity("Cube").set<components::MaterialInstance>(instance);

    REQUIRE(scene::deserialize_scene(scene, scene::serialize_scene(scene, resources), resources));

    const auto* loaded = scene.find_entity("Cube").get<components::MaterialInstance>();
    REQUIRE(loaded);
    REQUIRE(loaded->parameters.size() == 5);
    CHECK(std::get<f32>(loaded->parameters[0].value) == 0.5f);
    CHECK(std::get<Vector2>(loaded->parameters[1].value).y == 2.0f);
    CHECK(std::get<Vector3>(loaded->parameters[2].value).z == 3.0f);
    CHECK(loaded->parameters[3].name == "u_baseColor");
    CHECK(std::get<Vector4>(loaded->parameters[3].value).y == 0.25f);
    CHECK(loaded->parameters[3].texture_stage == 2);
    CHECK(std::get<Matrix4>(loaded->parameters[4].value).m[12] == 0.25f);
}

TEST_CASE_METHOD(test::ResourcesFixture, "load_scene skips material overrides it does not understand",
                 "[scene][serialize]") {
    const auto document = nlohmann::json::parse(R"({"entities": [{"name": "Cube", "components": {"MaterialInstance":
        {"Parameters": [{"Name": "u_new", "Type": "Double", "Value": 1.0},
                        {"Name": "u_broken", "Type": "Float", "Value": "text"},
                        {"Name": "u_ok", "Type": "Float", "Value": 2.0}]}}}]})");

    scene::Scene scene("Future");
    const auto report = scene::deserialize_scene(scene, document, resources);
    REQUIRE(report);
    CHECK(report->problems.size() == 2);

    const auto* loaded = scene.find_entity("Cube").get<components::MaterialInstance>();
    REQUIRE(loaded);
    REQUIRE(loaded->parameters.size() == 1);
    CHECK(loaded->parameters[0].name == "u_ok");
}

TEST_CASE_METHOD(test::ResourcesFixture, "Scenes store field keys and enum names", "[scene][serialize]") {
    scene::Scene scene("Format");
    scene.create_entity("Lamp")
        .set<components::Light>({.type = components::Light::Type::Spot})
        .set<components::Camera>({.fov_y = 60.0f});

    const auto document = scene::serialize_scene(scene, resources);

    CHECK(document["version"] == scene::SCENE_VERSION);
    const auto& components = document["entities"][0]["components"];
    CHECK(components["Light"]["type"] == "Spot");
    CHECK(components["Camera"]["fov_y"] == 60.0f);
    CHECK(document["render"]["post"]["tonemap"] == "ACES");
}

TEST_CASE_METHOD(test::ResourcesFixture, "Scenes saved before versions existed still open", "[scene][serialize]") {
    const auto document = nlohmann::json::parse(R"json({
        "scene": "Old",
        "render": {"Post": {"Exposure": 2.0, "Tonemap": 3, "SsaoRadius": 0.25}, "Shadows": {"CascadeCount": 4},
                   "EnvironmentIntensity": 0.5, "Environment": ""},
        "entities": [{"name": "Lamp", "components": {
            "Transform": {"Position": {"x": 1.0, "y": 2.0, "z": 3.0}},
            "Light": {"Type": 2, "InnerAngleDeg": 12.0, "Shadows": true},
            "Camera": {"FOV (Y)": 70.0, "Near Plane": 0.5},
            "RigidBody": {"Motion": 0, "Body": 7},
            "Collider": {"Shape": 1, "Half Extents": {"x": 4.0, "y": 5.0, "z": 6.0}},
            "MeshRenderer": {"Mesh": "__default_cube", "MeshUuid": "0123456789abcdef0123456789abcdef",
                             "Material": "__default_material", "Cast Shadow": false},
            "MaterialInstance": {"Parameters": [{"Name": "u_ok", "Type": "Float", "Value": 2.0, "Stage": 0}]}
        }, "children": [{"name": "Bulb", "components": {"Transform": {"Scale": {"x": 2.0, "y": 2.0, "z": 2.0}}}}]}]
    })json");

    scene::Scene scene("Loaded");
    const auto report = scene::deserialize_scene(scene, document, resources);
    REQUIRE(report);
    CHECK(report->problems.empty());

    CHECK(scene.render_settings().post.exposure == 2.0f);
    CHECK(scene.render_settings().post.tonemap == rendering::Tonemap::Gt7);
    CHECK(scene.render_settings().post.ssao_radius == 0.25f);
    CHECK(scene.render_settings().shadows.cascade_count == 4);
    CHECK(scene.render_settings().environment_intensity == 0.5f);

    const auto lamp = scene.find_entity("Lamp");
    REQUIRE(lamp.is_valid());
    CHECK(lamp.get<components::Transform>()->position == Vector3{1.0f, 2.0f, 3.0f});
    CHECK(lamp.get<components::Light>()->type == components::Light::Type::Spot);
    CHECK(lamp.get<components::Light>()->inner_cone_angle_deg == 12.0f);
    CHECK(lamp.get<components::Light>()->cast_shadows);
    CHECK(lamp.get<components::Camera>()->fov_y == 70.0f);
    CHECK(lamp.get<components::Camera>()->near_plane == 0.5f);
    CHECK(lamp.get<components::RigidBody>()->motion == physics::MotionType::Static);
    CHECK(lamp.get<components::RigidBody>()->body == physics::INVALID_BODY);
    CHECK(lamp.get<components::Collider>()->shape == physics::ColliderShape::Sphere);
    CHECK(lamp.get<components::Collider>()->half_extents == Vector3{4.0f, 5.0f, 6.0f});
    CHECK(lamp.get<components::MeshRenderer>()->mesh == resources.cube_mesh());
    CHECK(lamp.get<components::MeshRenderer>()->material == resources.default_material());
    CHECK_FALSE(lamp.get<components::MeshRenderer>()->cast_shadow);
    REQUIRE(lamp.get<components::MaterialInstance>()->parameters.size() == 1);
    REQUIRE(lamp.children().size() == 1);
    CHECK(lamp.children().front().get<components::Transform>()->scale.x == 2.0f);
}

TEST_CASE_METHOD(test::ResourcesFixture, "A scene opens around the parts that are damaged", "[scene][serialize]") {
    const auto document = nlohmann::json::parse(R"({"version": 1, "entities": [
        7,
        {"name": "Hero", "components": {
            "Transform": {"position": "far away", "scale": {"x": 3.0}},
            "Light": {"type": "Laser"},
            "MeshRenderer": {"mesh": {"name": "Assets/gone.glb#m0_p0"}},
            "Teleporter": {}
        }}
    ]})");

    scene::Scene scene("Damaged");
    const auto report = scene::deserialize_scene(scene, document, resources);

    REQUIRE(report);
    const auto mentions = [&](const std::string& text) {
        return std::ranges::any_of(report->problems, [&](const std::string& p) { return p.contains(text); });
    };
    CHECK(report->problems.size() == 5);
    CHECK(mentions("Hero/Transform: 'position'"));
    CHECK(mentions("Hero/Light: 'type'"));
    CHECK(mentions("Hero/MeshRenderer: 'mesh'"));
    CHECK(mentions("Assets/gone.glb#m0_p0"));
    CHECK(mentions("Hero/Teleporter"));
    CHECK(scene.find_entity("Hero").get<components::Transform>()->scale.x == 3.0f);
}

TEST_CASE_METHOD(test::ResourcesFixture, "A scene that cannot be opened leaves the current one alone",
                 "[scene][serialize]") {
    const test::ProjectFolder folder{"scene_errors"};
    scene::Scene scene("Current");
    scene.create_entity("Kept");

    const auto error_for = [&](const std::string& text) {
        const auto file = folder.add_text("Assets/Bad.starscene", text);
        const auto report = scene::load_scene(scene, file, resources);
        REQUIRE_FALSE(report);
        CHECK(report.error().subject == file.string());
        return report.error().code;
    };

    CHECK(error_for("{\n\"entities\": [") == scene::SceneError::Malformed);
    CHECK(error_for("[]") == scene::SceneError::Malformed);
    CHECK(error_for(R"({"version": "one"})") == scene::SceneError::Malformed);
    CHECK(error_for(R"({"version": 999})") == scene::SceneError::NewerVersion);
    CHECK(scene::load_scene(scene, folder.root() / "none.starscene", resources).error() == scene::SceneError::NotFound);
    CHECK(scene.find_entity("Kept").is_valid());
}

TEST_CASE_METHOD(test::ResourcesFixture, "A failed save keeps the scene file that was there", "[scene][serialize]") {
    const test::ProjectFolder folder{"scene_save"};
    const auto file = folder.root() / "Assets/Main.starscene";
    scene::Scene scene("Saved");
    scene.create_entity("Good");
    REQUIRE(scene::save_scene(scene, file, resources));
    const auto before = read_file(file);

    scene.create_entity("Broken \xff name");
    const auto saved = scene::save_scene(scene, file, resources);

    REQUIRE_FALSE(saved);
    CHECK(saved.error() == scene::SceneError::WriteFailed);
    CHECK(read_file(file) == before);
    CHECK(std::ranges::distance(std::filesystem::directory_iterator{file.parent_path()}) == 1);
}

static nlohmann::json scene_with_sky(const nlohmann::json& other_entities) {
    auto document = nlohmann::json::parse(R"({"version": 1, "entities": [
        {"name": "Sky", "components": {"Atmosphere": {
            "turbidity": 3.0, "sun_elevation": 0.5, "sun_azimuth": 0.0, "sun_intensity": 1.6, "enabled": true}}}]})");
    for (const auto& entity : other_entities)
        document["entities"].push_back(entity);
    return document;
}

TEST_CASE_METHOD(test::ResourcesFixture, "The sun of an older sky becomes a directional light", "[scene][serialize]") {
    scene::Scene scene("Sky");
    const auto report = scene::deserialize_scene(scene, scene_with_sky(nlohmann::json::array()), resources);
    REQUIRE(report);
    CHECK(report->problems.empty());

    CHECK(scene.find_entity("Sky").get<components::Atmosphere>()->turbidity == 3.0f);
    const auto sun = scene.find_entity("Sun");
    REQUIRE(sun.is_valid());
    const auto* light = sun.get<components::Light>();
    REQUIRE(light);
    CHECK(light->type == components::Light::Type::Directional);
    const auto direction = ecs::world_forward(sun);
    CHECK(direction.y == Catch::Approx(-std::sin(0.5f)));
    CHECK(direction.z == Catch::Approx(-std::cos(0.5f)));
    CHECK(light->intensity == 1.6f);
}

TEST_CASE_METHOD(test::ResourcesFixture, "An older sky follows the directional light the scene already has",
                 "[scene][serialize]") {
    const auto lit = nlohmann::json::parse(R"([{"name": "Rig", "children": [{"name": "Key", "components": {
        "Light": {"type": "Directional", "direction": {"x": 0.0, "y": -1.0, "z": 0.0}}}}]}])");
    scene::Scene scene("Sky");
    REQUIRE(scene::deserialize_scene(scene, scene_with_sky(lit), resources));

    CHECK_FALSE(scene.find_entity("Sun").is_valid());
    CHECK(ecs::world_forward(scene.find_entity("Rig").children().front()).y == Catch::Approx(-1.0f));
}

TEST_CASE_METHOD(test::ResourcesFixture, "An older light direction becomes the rotation of its entity",
                 "[scene][serialize]") {
    const auto document = nlohmann::json::parse(R"({"version": 2, "entities": [
        {"name": "Lamp", "components": {
            "Transform": {"position": {"x": 1.0, "y": 2.0, "z": 3.0}},
            "Light": {"type": "Spot", "direction": {"x": 0.6, "y": -0.8, "z": 0.0}}}},
        {"name": "Bulb", "components": {
            "Transform": {"rotation": {"x": 0.0, "y": 1.0, "z": 0.0, "w": 0.0}},
            "Light": {"type": "Point", "direction": {"x": 0.0, "y": -1.0, "z": 0.0}}}}]})");
    scene::Scene scene("Lamps");
    REQUIRE(scene::deserialize_scene(scene, document, resources));

    const auto lamp = scene.find_entity("Lamp");
    CHECK(lamp.get<components::Transform>()->position.y == 2.0f);
    const auto direction = ecs::world_forward(lamp);
    CHECK(direction.x == Catch::Approx(0.6f));
    CHECK(direction.y == Catch::Approx(-0.8f));
    CHECK(scene.find_entity("Bulb").get<components::Transform>()->rotation.y == 1.0f);
}

TEST_CASE_METHOD(test::ResourcesFixture, "Saving a scene keeps the assets that were missing", "[scene][serialize]") {
    const test::ProjectFolder folder{"scene_missing"};
    resources.set_asset_root(folder.root());
    const auto document = nlohmann::json::parse(R"({"version": 2,
        "render": {"environment": {"name": "Assets/sky.hdr", "uuid": "11111111111111111111111111111111"}},
        "entities": [{"name": "Hero", "components": {"MeshRenderer": {
            "mesh": {"name": "Assets/hero.glb#m0_p0", "uuid": "22222222222222222222222222222222"},
            "material": {"name": "Assets/gold.starmat", "uuid": "33333333333333333333333333333333"}}}}]})");
    scene::Scene scene("Missing");
    const auto report = scene::deserialize_scene(scene, document, resources);
    REQUIRE(report);
    CHECK(report->problems.size() == 3);

    const auto saved = scene::serialize_scene(scene, resources);
    CHECK(saved["render"]["environment"] == document["render"]["environment"]);
    const auto& renderer = saved["entities"][0]["components"]["MeshRenderer"];
    CHECK(renderer["mesh"]["name"] == "Assets/hero.glb#m0_p0");
    CHECK(renderer["mesh"]["uuid"] == "22222222222222222222222222222222");
    CHECK(renderer["material"]["name"] == "Assets/gold.starmat");

    const auto hero = scene.find_entity("Hero");
    CHECK(resources.get(hero.get<components::MeshRenderer>()->material)->albedo_color ==
          Vector4{1.0f, 0.0f, 1.0f, 1.0f});

    folder.add_material("Assets/gold.starmat", {{"metallic", 1.0}});
    const auto reopened = scene::deserialize_scene(scene, saved, resources);
    REQUIRE(reopened);
    CHECK(reopened->problems.size() == 2);
    const auto gold = scene.find_entity("Hero").get<components::MeshRenderer>()->material;
    REQUIRE(resources.get(gold));
    CHECK(resources.get(gold)->metallic == 1.0f);
}
