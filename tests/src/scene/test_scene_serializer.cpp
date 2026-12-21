#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

using namespace star;

TEST_CASE("serialize_scene / load_scene round-trips entities, transforms and tags", "[scene][serialize]") {
    scene::Scene scene("SerializerTestScene");

    scene.create_entity("Cube")
        .set<components::Transform>({.position = Vector3{1.0f, 2.0f, 3.0f}})
        .add<components::PrimaryCamera>();
    scene.create_entity("Sphere").set<components::Transform>({.position = Vector3{-5.0f, 0.0f, 0.0f}});

    const nlohmann::json snapshot = scene::serialize_scene(scene);

    scene.find_entity("Cube").get_mut<components::Transform>()->position = Vector3{99.0f, 99.0f, 99.0f};

    scene::load_scene(scene, snapshot);

    const auto cube = scene.find_entity("Cube");
    REQUIRE(cube.is_valid());
    REQUIRE(cube.try_get<components::Transform>()->position.x == Catch::Approx(1.0f));
    REQUIRE(cube.try_get<components::Transform>()->position.y == Catch::Approx(2.0f));
    REQUIRE(cube.has<components::PrimaryCamera>());

    const auto sphere = scene.find_entity("Sphere");
    REQUIRE(sphere.is_valid());
    REQUIRE(sphere.try_get<components::Transform>()->position.x == Catch::Approx(-5.0f));
}

TEST_CASE("serialize_scene preserves parent/child hierarchy", "[scene][serialize]") {
    scene::Scene scene("Tree");

    auto parent = scene.create_entity("Parent");
    parent.set<components::Transform>({.position = Vector3{5.0f, 0.0f, 0.0f}});
    auto child = scene.create_entity("Child");
    child.set<components::Transform>({.position = Vector3{1.0f, 0.0f, 0.0f}});
    child.child_of(parent);

    const nlohmann::json document = scene::serialize_scene(scene);

    REQUIRE(document["entities"].size() == 1);
    REQUIRE(document["entities"][0]["name"] == "Parent");
    REQUIRE(document["entities"][0].contains("children"));
    REQUIRE(document["entities"][0]["children"].size() == 1);
    CHECK(document["entities"][0]["children"][0]["name"] == "Child");
    
    scene::Scene reloaded("TreeReloaded");
    scene::load_scene(reloaded, document);
    const nlohmann::json round_tripped = scene::serialize_scene(reloaded);

    CHECK(round_tripped["entities"] == document["entities"]);
}

TEST_CASE("serialize_scene / load_scene round-trips material instance overrides", "[scene][serialize]") {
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

    scene::load_scene(scene, scene::serialize_scene(scene));

    const auto* loaded = scene.find_entity("Cube").try_get<components::MaterialInstance>();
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

TEST_CASE("load_scene skips material overrides it does not understand", "[scene][serialize]") {
    const auto document = nlohmann::json::parse(R"({"entities": [{"name": "Cube", "components": {"MaterialInstance":
        {"Parameters": [{"Name": "u_new", "Type": "Double", "Value": 1.0},
                        {"Name": "u_broken", "Type": "Float", "Value": "text"},
                        {"Name": "u_ok", "Type": "Float", "Value": 2.0}]}}}]})");

    scene::Scene scene("Future");
    scene::load_scene(scene, document);

    const auto* loaded = scene.find_entity("Cube").try_get<components::MaterialInstance>();
    REQUIRE(loaded);
    REQUIRE(loaded->parameters.size() == 1);
    CHECK(loaded->parameters[0].name == "u_ok");
}
