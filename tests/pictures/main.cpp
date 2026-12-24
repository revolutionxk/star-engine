#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include <SDL3/SDL_hints.h>
#include <spdlog/fmt/fmt.h>

#include "picture.hpp"
#include "star/core/job_system.hpp"
#include "star/core/logger.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/graphics/texture.hpp"
#include "star/platform/window.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/renderer.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_render_extractor.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::pictures {
    constexpr u32 WIDTH = 480;
    constexpr u32 HEIGHT = 270;
    constexpr u32 FRAMES = 60;
    constexpr u32 MOST_FRAMES_FOR_LIGHT = 4000;
    constexpr u32 FRAMES_FOR_REFLECTIONS = 150;
    constexpr f32 FRAME_SECONDS = 1.0f / 60.0f;
    constexpr u32 COPY_VIEW = 250;

    static Picture read(graphics::Device& device, const Handle<graphics::Texture> source) {
        auto& gpu = *device.context();
        const auto copy = device.create_readback_texture(WIDTH, HEIGHT);
        gpu.blit(COPY_VIEW, copy, 0, 0, source, 0, 0, WIDTH, HEIGHT);
        std::vector<u8> pixels(std::size_t{WIDTH} * HEIGHT * 4);
        gpu.finish_read(gpu.read_texture(copy, pixels.data()));
        device.destroy_texture(copy);

        Picture picture{WIDTH, HEIGHT, {}};
        picture.pixels.reserve(std::size_t{WIDTH} * HEIGHT * 3);
        for (std::size_t i = 0; i < pixels.size(); i += 4)
            picture.pixels.insert(picture.pixels.end(), {pixels[i], pixels[i + 1], pixels[i + 2]});
        return picture;
    }

    static std::optional<Picture> draw(const std::filesystem::path& project, const std::string& scene_name) {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
        const auto window = platform::Window::create();
        if (!window->create({.title = "Pictures",
                             .video_mode = {.size = {static_cast<f32>(WIDTH), static_cast<f32>(HEIGHT)}},
                             .starts_hidden = true}))
            return std::nullopt;

        JobSystem jobs;
        const auto device = graphics::Device::create({
            .platform = window->platform_data(),
            .window_size = window->size(),
            .vsync = false,
#ifdef STAR_PLATFORM_WINDOWS
            .draws_in_software = true,
#endif
        });
        if (!device)
            return std::nullopt;

        resources::ResourceManager resources{*device};
        resources.work_with(jobs);
        resources.compile_programs();
        resources.set_asset_root(project);
        scene::Scene scene{"Picture"};
        const auto file = project / "Assets" / "Scenes" / (scene_name + ".starscene");
        if (const auto loaded = scene::load_scene(scene, file, resources); !loaded) {
            fmt::print("{}\n", describe(loaded.error()));
            return std::nullopt;
        }

        rendering::Renderer renderer{*device, resources, jobs};
        rendering::Viewport viewport{*device, rendering::ViewportOutput::Texture};
        viewport.resize(WIDTH, HEIGHT);
        const auto view = renderer.add_view({.viewport = &viewport});

        scene::SceneRenderExtractor extractor;
        extractor.set_resource_manager(&resources);
        rendering::RenderScene drawn;
        while (!resources.are_programs_ready())
            std::this_thread::yield();
        const auto draw_frames = [&](const u32 most, const f32 seconds_each, const auto& is_done) {
            for (u32 frame = 0; frame < most && !is_done(); ++frame) {
                extractor.extract(scene, drawn);
                renderer.render(&drawn, seconds_each);
                jobs.wait_idle();
            }
        };
        const auto never = [] { return false; };
        draw_frames(FRAMES, FRAME_SECONDS, never);
        draw_frames(MOST_FRAMES_FOR_LIGHT, 0.0f, [&] { return renderer.has_settled_light(); });
        draw_frames(FRAMES_FOR_REFLECTIONS, FRAME_SECONDS, never);
        const auto stats = device->context()->frame_stats();
        fmt::print("{}: {} objects, {} draw calls, {} triangles\n", device->caps().renderer_name,
                   drawn.renderables.size(), stats.draw_calls, stats.triangles);
        auto picture = read(*device, viewport.color_texture());
        renderer.remove_view(view);
        return picture;
    }

    static int check(const std::vector<std::string>& arguments) {
        if (arguments.size() < 5) {
            fmt::print("usage: star_engine_pictures <project> <scene> <reference.jpg> <results folder> [--keep]\n");
            return EXIT_FAILURE;
        }
        const std::filesystem::path reference_file{arguments[3]};
        const auto drawn = draw(arguments[1], arguments[2]);
        if (!drawn) {
            fmt::print("{} was not drawn\n", arguments[2]);
            return EXIT_FAILURE;
        }
        if (arguments.size() > 5 && arguments[5] == "--keep")
            return drawn->save(reference_file) ? EXIT_SUCCESS : EXIT_FAILURE;

        const auto name = reference_file.stem().string();
        const std::filesystem::path results{arguments[4]};
        const auto result_file = results / (name + ".jpg");
        const auto result = drawn->save(result_file) ? Picture::open(result_file) : std::nullopt;
        const auto reference = Picture::open(reference_file);
        const auto comparison = result && reference ? compare(*result, *reference) : std::nullopt;
        if (!comparison) {
            fmt::print("{} has no reference picture of this size\n", name);
            return EXIT_FAILURE;
        }
        fmt::print("{}: {:.2f}% changed, {:.2f} on average\n", name, comparison->changed * 100.0f, comparison->average);
        if (comparison->is_close())
            return EXIT_SUCCESS;
        (void)comparison->difference.save(results / (name + " difference.jpg"));
        return EXIT_FAILURE;
    }
} // namespace star::pictures

int main(const int count, char** values) {
    star::Logger::initialize(star::LogLevel::Warn);
    const int code = star::pictures::check({values, values + count});
    star::Logger::shutdown();
    return code;
}
