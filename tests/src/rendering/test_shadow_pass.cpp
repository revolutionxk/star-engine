#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/scene_builder.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/frame_context.hpp"
#include "star/rendering/passes/shadow_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_render_extractor.hpp"

using namespace star;

static bool covers(const Matrix4& cascade, const Vector3& point) {
    const Vector4 clip = cascade * Vector4{point.x, point.y, point.z, 1.0f};
    return std::abs(clip.x) <= 1.0f && std::abs(clip.y) <= 1.0f;
}

TEST_CASE("Every view gets shadows around its own camera", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    rendering::ShadowPass shadows{device, resources, system};
    auto& context = device.recording();

    auto scene = test::empty_scene();
    test::add_sun(scene);
    test::add_cube(scene, resources, {0.0f, 0.0f, 0.0f});
    test::add_cube(scene, resources, {500.0f, 0.0f, 0.0f});

    rendering::Viewport scene_view{device};
    rendering::Viewport game_view{device};
    scene_view.set_camera({}, {.position = {500.0f, 0.0f, 2.0f}});
    game_view.set_camera({}, {.position = {0.0f, 0.0f, 2.0f}});

    rendering::ViewAllocator views{context};
    const auto cascade_seen_by = [&](rendering::Viewport& viewport) {
        const rendering::FrameContext frame{device, resources, views, &scene, &viewport, nullptr, 0.0f, 1};
        context.clear_recording();
        shadows.render({frame, context, views.acquire("Shadow")});
        system.render(scene, context, views.acquire("Scene"), &viewport);
        const auto& cascades = context.matrices("u_cascadeViewProj");
        REQUIRE_FALSE(cascades.empty());
        return cascades.front();
    };

    CHECK(covers(cascade_seen_by(scene_view), {500.0f, 0.0f, 0.0f}));
    CHECK(covers(cascade_seen_by(game_view), {0.0f, 0.0f, 0.0f}));
}

static rendering::RenderScene sunlit_object(const components::MeshRenderer& renderer) {
    scene::Scene scene{"Shadows"};
    scene.create_entity("Object").set<components::Transform>({}).set<components::MeshRenderer>(renderer);

    rendering::RenderScene out;
    scene::SceneRenderExtractor{}.extract(scene, out);
    test::add_sun(out);
    return out;
}

TEST_CASE("Only objects that cast shadows are drawn into the shadow map", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    rendering::ShadowPass shadows{device, resources, system};
    auto& context = device.recording();

    rendering::Viewport viewport{device};
    viewport.set_camera({}, {.position = {0.0f, 0.0f, 5.0f}});
    rendering::ViewAllocator views{context};

    const auto shadow_draws = [&](const bool cast_shadow) {
        const auto scene = sunlit_object({.mesh = resources.cube_mesh(), .cast_shadow = cast_shadow});
        const rendering::FrameContext frame{device, resources, views, &scene, &viewport};
        context.clear_recording();
        shadows.render({frame, context, views.acquire("Shadow")});
        return context.draw_count();
    };

    CHECK(shadow_draws(true) > 0);
    CHECK(shadow_draws(false) == 0);
}

TEST_CASE("Objects that do not receive shadows are lit without them", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    system.set_shadow({.cascade_count = 3, .enabled = true});
    auto& context = device.recording();

    rendering::Viewport viewport{device};
    viewport.set_camera({}, {.position = {0.0f, 0.0f, 5.0f}});

    const auto cascades_used = [&](const bool receive_shadow) {
        const auto scene = sunlit_object({.mesh = resources.cube_mesh(), .receive_shadow = receive_shadow});
        context.clear_recording();
        system.render(scene, context, 0, &viewport);
        const auto& params = context.vectors("u_shadowParams");
        REQUIRE(params.size() == 1);
        return params.front().x;
    };

    CHECK(cascades_used(true) == 3.0f);
    CHECK(cascades_used(false) == 0.0f);
}

TEST_CASE("Shadow maps skip objects that cannot shade the view", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    rendering::ShadowPass shadows{device, resources, system};
    auto& context = device.recording();

    rendering::Viewport viewport{device};
    viewport.set_camera({}, {.position = {0.0f, 0.0f, 5.0f}});
    rendering::ViewAllocator views{context};

    const auto shadow_draws = [&](const Vector3& position) {
        auto scene = test::empty_scene();
        test::add_sun(scene);
        test::add_cube(scene, resources, position);
        const rendering::FrameContext frame{device, resources, views, &scene, &viewport};
        context.clear_recording();
        shadows.render({frame, context, views.acquire("Shadow")});
        return context.draw_count();
    };

    const Vector3 towards_sun = Vector3{-0.3f, 1.0f, -0.2f}.normalized();

    CHECK(shadow_draws({0.0f, 0.0f, 0.0f}) > 0);
    CHECK(shadow_draws(towards_sun * 2000.0f) > 0);
    CHECK(shadow_draws(towards_sun * -2000.0f) == 0);
    CHECK(shadow_draws({2000.0f, 0.0f, 0.0f}) == 0);
}
