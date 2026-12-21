#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_render_extractor.hpp"

using namespace star;

TEST_CASE("SceneRenderExtractor composes parent world transform into children", "[scene][hierarchy]") {
    scene::Scene scene("Hierarchy");

    constexpr graphics::ResourceHandle<resources::Mesh> mesh{1, 1};

    auto parent = scene.create_entity("Parent");
    parent.set<components::Transform>({.position = Vector3{10.0f, 0.0f, 0.0f}})
        .set<components::MeshRenderer>({.mesh = mesh});

    auto child = scene.create_entity("Child");
    child.set<components::Transform>({.position = Vector3{1.0f, 0.0f, 0.0f}})
        .set<components::MeshRenderer>({.mesh = mesh});
    child.child_of(parent);

    scene::SceneRenderExtractor extractor;
    rendering::RenderScene render_scene;
    extractor.extract(scene, render_scene);

    REQUIRE(render_scene.renderables.size() == 2);

    bool child_is_at_world_11 = false;
    bool parent_is_at_world_10 = false;
    for (const auto& r : render_scene.renderables) {
        if (r.world_position.x == Catch::Approx(11.0f))
            child_is_at_world_11 = true;
        if (r.world_position.x == Catch::Approx(10.0f))
            parent_is_at_world_10 = true;
    }
    CHECK(parent_is_at_world_10);
    CHECK(child_is_at_world_11);
}

TEST_CASE("SceneRenderExtractor leaves unparented entities at their local transform", "[scene][hierarchy]") {
    scene::Scene scene("Flat");
    constexpr graphics::ResourceHandle<resources::Mesh> mesh{1, 1};

    scene.create_entity("Solo")
        .set<components::Transform>({.position = Vector3{5.0f, 2.0f, -3.0f}})
        .set<components::MeshRenderer>({.mesh = mesh});

    scene::SceneRenderExtractor extractor;
    rendering::RenderScene render_scene;
    extractor.extract(scene, render_scene);

    REQUIRE(render_scene.renderables.size() == 1);
    CHECK(render_scene.renderables[0].world_position.x == Catch::Approx(5.0f));
    CHECK(render_scene.renderables[0].world_position.y == Catch::Approx(2.0f));
    CHECK(render_scene.renderables[0].world_position.z == Catch::Approx(-3.0f));
}

TEST_CASE("SceneRenderExtractor places a parented light and camera in world space", "[scene][hierarchy]") {
    scene::Scene scene("Car");

    const auto quarter_turn = Quaternion::from_euler(0.0f, radians(90.0f), 0.0f);
    auto car = scene.create_entity("Car");
    car.set<components::Transform>(
        {.position = Vector3{100.0f, 0.0f, 0.0f}, .rotation = quarter_turn, .scale = Vector3{2.0f, 2.0f, 2.0f}});

    scene.create_entity("Headlight")
        .set<components::Transform>({.position = Vector3{0.0f, 1.0f, 0.0f}})
        .set<components::Light>({.type = components::Light::Type::Spot, .direction = Vector3{0.0f, 0.0f, -1.0f}})
        .child_of(car);
    scene.create_entity("Dashcam")
        .set<components::Transform>({.position = Vector3{0.0f, 2.0f, 0.0f}})
        .set<components::Camera>({})
        .add<components::PrimaryCamera>()
        .child_of(car);

    scene::SceneRenderExtractor extractor;
    rendering::RenderScene render_scene;
    extractor.extract(scene, render_scene);

    const Vector3 forward = quarter_turn * Vector3{0.0f, 0.0f, -1.0f};

    REQUIRE(render_scene.lights.size() == 1);
    const auto& light = render_scene.lights[0];
    CHECK(light.position.x == Catch::Approx(100.0f));
    CHECK(light.position.y == Catch::Approx(2.0f));
    CHECK(light.direction.dot(forward) == Catch::Approx(1.0f));

    REQUIRE(render_scene.primary_camera.has_value());
    const auto& camera = *render_scene.primary_camera;
    CHECK(camera.position.x == Catch::Approx(100.0f));
    CHECK(camera.position.y == Catch::Approx(4.0f));
    CHECK((camera.rotation * Vector3{0.0f, 0.0f, -1.0f}).dot(forward) == Catch::Approx(1.0f));
}

TEST_CASE("SceneRenderExtractor inherits transforms through a parent that has none", "[scene][hierarchy]") {
    scene::Scene scene("Group");
    constexpr graphics::ResourceHandle<resources::Mesh> mesh{1, 1};

    auto car = scene.create_entity("Car");
    car.set<components::Transform>({.position = Vector3{10.0f, 0.0f, 0.0f}});
    auto group = scene.create_entity("Group");
    group.child_of(car);
    scene.create_entity("Wheel")
        .set<components::Transform>({.position = Vector3{1.0f, 0.0f, 0.0f}})
        .set<components::MeshRenderer>({.mesh = mesh})
        .child_of(group);

    scene::SceneRenderExtractor extractor;
    rendering::RenderScene render_scene;
    extractor.extract(scene, render_scene);

    REQUIRE(render_scene.renderables.size() == 1);
    CHECK(render_scene.renderables[0].world_position.x == Catch::Approx(11.0f));
}

TEST_CASE("SceneRenderExtractor extracts a light that has no Transform", "[scene][lights]") {
    scene::Scene scene("Sunny");
    scene.create_entity("Sun").set<components::Light>({.direction = Vector3{0.0f, -1.0f, 0.0f}, .intensity = 3.0f});

    scene::SceneRenderExtractor extractor;
    rendering::RenderScene render_scene;
    extractor.extract(scene, render_scene);

    REQUIRE(render_scene.lights.size() == 1);
    CHECK(render_scene.lights[0].intensity == 3.0f);
    CHECK(render_scene.lights[0].direction.y == Catch::Approx(-1.0f));
}
