#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/scene_builder.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/frame_context.hpp"
#include "star/rendering/passes/shadow_pass.hpp"
#include "star/rendering/systems/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"

using namespace star;

static bool covers(const Matrix4& cascade, const Vector3& point) {
    const Vector4 clip = cascade * Vector4{point.x, point.y, point.z, 1.0f};
    return std::abs(clip.x) <= 1.0f && std::abs(clip.y) <= 1.0f;
}

TEST_CASE("Every view gets shadows around its own camera", "[rendering][shadows]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    systems::RenderSystem system{device, resources};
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
