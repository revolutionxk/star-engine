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
    const Vector4 place = cascade * Vector4{point.x, point.y, point.z, 1.0f};
    return std::abs(place.x - 0.25f) <= 0.25f && std::abs(place.y - 0.25f) <= 0.25f;
}

static u32 casters_drawn(rendering::RenderSystem& system, rendering::ShadowPass& shadows,
                         const rendering::RenderContext& context, test::RecordingContext& recording) {
    recording.clear_recording();
    system.begin_frame(*context.frame.scene, context.frame.viewport->camera_position());
    shadows.render(context);
    return recording.instance_count();
}

TEST_CASE("Every view gets shadows around its own camera", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    rendering::ShadowPass shadows{device, system};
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
        system.begin_frame(scene, viewport.camera_position());
        system.begin_view(viewport);
        shadows.render({frame, context, views.acquire("Shadow")});
        context.clear_recording();
        system.draw_opaque(context, views.acquire("Scene"), viewport);
        const auto& cascades = context.matrices("u_cascades");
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
    rendering::ShadowPass shadows{device, system};
    auto& context = device.recording();

    rendering::Viewport viewport{device};
    viewport.set_camera({}, {.position = {0.0f, 0.0f, 5.0f}});
    rendering::ViewAllocator views{context};

    const auto shadow_draws = [&](const bool cast_shadow) {
        const auto scene = sunlit_object({.mesh = resources.cube_mesh(), .cast_shadow = cast_shadow});
        const rendering::FrameContext frame{device, resources, views, &scene, &viewport};
        return casters_drawn(system, shadows, {frame, context, views.acquire("Shadow")}, context);
    };

    CHECK(shadow_draws(true) > 0);
    CHECK(shadow_draws(false) == 0);
}

TEST_CASE("Shadow maps skip objects that cannot shade the view", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    rendering::ShadowPass shadows{device, system};
    auto& context = device.recording();

    rendering::Viewport viewport{device};
    viewport.set_camera({}, {.position = {0.0f, 0.0f, 5.0f}});
    rendering::ViewAllocator views{context};

    const auto shadow_draws = [&](const Vector3& position) {
        auto scene = test::empty_scene();
        test::add_sun(scene);
        test::add_cube(scene, resources, position);
        const rendering::FrameContext frame{device, resources, views, &scene, &viewport};
        return casters_drawn(system, shadows, {frame, context, views.acquire("Shadow")}, context);
    };

    const Vector3 towards_sun = Vector3{-0.3f, 1.0f, -0.2f}.normalized();

    CHECK(shadow_draws({0.0f, 0.0f, 0.0f}) > 0);
    CHECK(shadow_draws(towards_sun * 2000.0f) > 0);
    CHECK(shadow_draws(towards_sun * -2000.0f) == 0);
    CHECK(shadow_draws({2000.0f, 0.0f, 0.0f}) == 0);
}
