#include <string>

#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/scene_builder.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/frame_context.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/rendering/passes/shadow_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/material/material.hpp"

using namespace star;

TEST_CASE("Scenes larger than the frame can hold are cut short instead of overflowing", "[rendering][limits]") {
    REQUIRE(test::HeadlessBgfx::ready());

    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    rendering::RenderSystem system{device, resources};
    auto& context = device.recording();

    rendering::Viewport viewport{device};
    viewport.set_camera({}, {.position = {0.0f, 0.0f, 10.0f}});

    auto scene = test::empty_scene();
    test::add_sun(scene);
    for (u32 i = 0; i < 5; ++i) {
        auto& cube = test::add_cube(scene, resources, {static_cast<f32>(i) - 2.0f, 0.0f, 0.0f});
        cube.material = resources.add("material " + std::to_string(i),
                                      resources::Material{.alpha_mode = resources::AlphaMode::Mask});
    }

    rendering::ViewAllocator views{context};
    const rendering::FrameContext frame{device, resources, views, &scene, &viewport};

    system.begin_frame(scene, viewport.camera_position());
    system.begin_view(viewport);
    context.limit_draws(3);

    SECTION("objects") {
        system.draw_opaque(context, 0, viewport);
        CHECK(context.draw_count() == 3);
    }

    SECTION("shadow casters") {
        rendering::ShadowPass pass{device, system};
        pass.render({frame, context, views.acquire("Shadow")});
        CHECK(context.draw_count() == 3);
    }

    SECTION("pickable objects") {
        rendering::PickingPass pass{device, system};
        pass.request({.x = 1, .y = 1});
        pass.render({frame, context, views.acquire("Picking")});
        CHECK(context.draw_count() == 3);
    }
}
