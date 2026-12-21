#include <catch2/catch_test_macros.hpp>

#include "helpers/approx.hpp"
#include "helpers/headless_device.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/systems/render_system.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

using namespace star;

static rendering::RenderScene scene_with_cube_at(const resources::ResourceManager& resources, const f32 x) {
    rendering::RenderScene scene;
    scene.name = "Motion";
    scene.active = true;
    scene.renderables.push_back({.model_matrix = Matrix4::translate({x, 0.0f, 0.0f}),
                                 .world_position = {x, 0.0f, 0.0f},
                                 .mesh = resources.cube_mesh(),
                                 .entity_id = 42});
    return scene;
}

static f32 previous_x(systems::RenderSystem& system, test::RecordingContext& context,
                      const rendering::RenderScene& scene, rendering::Viewport& viewport) {
    context.clear_recording();
    system.render(scene, context, 0, &viewport);
    const auto& previous = context.matrices("u_prevModel");
    REQUIRE(previous.size() == 1);
    return previous.front()[3].x;
}

TEST_CASE("Every view remembers where an object was in its own last frame", "[rendering][motion]") {
    const test::HeadlessBgfx bgfx;
    REQUIRE(bgfx.ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    systems::RenderSystem system{device, resources};
    auto& context = device.recording();

    rendering::Viewport scene_view{device};
    rendering::Viewport game_view{device};
    const components::Transform eye{.position = {0.0f, 0.0f, 10.0f}};
    scene_view.set_camera({}, eye);
    game_view.set_camera({}, eye);

    const auto first = scene_with_cube_at(resources, 0.0f);
    system.render(first, context, 0, &scene_view);
    system.render(first, context, 1, &game_view);

    const auto second = scene_with_cube_at(resources, 1.0f);
    CHECK(previous_x(system, context, second, scene_view) == test::approx(0.0f));
    CHECK(previous_x(system, context, second, game_view) == test::approx(0.0f));

    const auto third = scene_with_cube_at(resources, 2.0f);
    CHECK(previous_x(system, context, third, scene_view) == test::approx(1.0f));
    CHECK(previous_x(system, context, third, game_view) == test::approx(1.0f));
}
