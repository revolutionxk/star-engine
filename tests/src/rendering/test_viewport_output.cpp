#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "star/rendering/frame_context.hpp"
#include "star/rendering/passes/tonemap_pass.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

using namespace star;

struct OutputFixture {
    OutputFixture() {
        REQUIRE(bgfx_ready);
    }

    void finish(rendering::Viewport& viewport) {
        viewport.allocate();
        rendering::TonemapPass tonemap{device, resources, settings};
        rendering::FxaaPass fxaa{device, resources, settings};
        rendering::ViewAllocator views{context};
        const rendering::FrameContext frame{device, resources, views, nullptr, &viewport};

        viewport.resources().publish(rendering::resource_names::LIT, viewport.hdr_color_texture());
        tonemap.render({frame, context, views.acquire("Tonemap")});
        fxaa.render({frame, context, views.acquire("Fxaa")});
    }

    bool bgfx_ready{test::HeadlessBgfx::ready()};
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    test::RecordingContext& context{device.recording()};
    rendering::PostProcessSettings settings;
};

TEST_CASE_METHOD(OutputFixture, "A window viewport is post-processed and ends in the window", "[rendering][viewport]") {
    rendering::Viewport viewport{device, rendering::ViewportOutput::Window};

    SECTION("with TAA") {
        settings.taa_enabled = true;
        finish(viewport);
        CHECK(context.draw_count() == 1);
    }

    SECTION("with FXAA") {
        settings.taa_enabled = false;
        settings.fxaa_enabled = true;
        finish(viewport);
        CHECK(context.draw_count() == 2);
    }

    CHECK(viewport.hdr_color_texture().is_valid());
    CHECK_FALSE(context.last_drawn_framebuffer().is_valid());
}

TEST_CASE_METHOD(OutputFixture, "A texture viewport ends in the texture it shows", "[rendering][viewport]") {
    rendering::Viewport viewport{device, rendering::ViewportOutput::Texture};
    finish(viewport);

    REQUIRE(context.draw_count() > 0);
    CHECK(viewport.color_texture().is_valid());
    CHECK(viewport.display_framebuffer().is_valid());
    CHECK(context.last_drawn_framebuffer() == viewport.display_framebuffer());
}

TEST_CASE_METHOD(OutputFixture, "The image is shown untouched when post-processing is off", "[rendering][viewport]") {
    settings.enabled = false;
    settings.exposure = 4.0f;
    settings.tonemap = rendering::Tonemap::Agx;

    rendering::Viewport viewport{device, rendering::ViewportOutput::Texture};
    finish(viewport);

    REQUIRE(context.draw_count() == 1);
    CHECK(context.last_drawn_framebuffer() == viewport.display_framebuffer());
    CHECK(context.vectors("u_postParams").back().y == 1.0f);
    CHECK(context.vectors("u_tonemapParams").back().x == static_cast<f32>(rendering::Tonemap::None));
}

TEST_CASE_METHOD(OutputFixture, "A minimized window keeps the last viewport size", "[rendering][viewport]") {
    rendering::Viewport viewport{device, rendering::ViewportOutput::Window};
    viewport.resize(640, 360);
    viewport.resize(0, 0);

    CHECK(viewport.width() == 640);
    CHECK(viewport.height() == 360);
}
