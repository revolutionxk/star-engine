#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "helpers/project_folder.hpp"
#include "star/core/job_system.hpp"
#include "star/resources/import/async_model_loader.hpp"
#include "star/resources/resource_manager.hpp"

using namespace star;

TEST_CASE("A model loaded in the background is registered under its asset name", "[resources][import]") {
    REQUIRE(test::HeadlessBgfx::ready());
    const test::ProjectFolder folder{"async_name"};
    test::HeadlessDevice device;
    resources::ResourceManager manager{device};
    JobSystem jobs;
    resources::AsyncModelLoader loader{jobs, manager};

    loader.enqueue(folder.add_model("test_cube.glb", "Assets/cube.glb"), "Assets/cube.glb");
    jobs.wait_idle();

    const auto completed = loader.poll();
    REQUIRE(completed.size() == 1);
    REQUIRE(completed.front().model);
    CHECK(manager.find<resources::Mesh>("Assets/cube.glb#m0_p0").is_valid());
}

TEST_CASE("Discarded model loads never arrive", "[resources][import]") {
    REQUIRE(test::HeadlessBgfx::ready());
    const test::ProjectFolder folder{"async_discard"};
    test::HeadlessDevice device;
    resources::ResourceManager manager{device};
    JobSystem jobs;
    resources::AsyncModelLoader loader{jobs, manager};

    loader.enqueue(folder.add_model("test_cube.glb", "Assets/cube.glb"), "Assets/cube.glb");
    loader.discard();
    jobs.wait_idle();

    CHECK(loader.poll().empty());
    CHECK_FALSE(manager.find<resources::Mesh>("Assets/cube.glb#m0_p0").is_valid());
}

TEST_CASE("A model that cannot be read arrives with its error", "[resources][import]") {
    REQUIRE(test::HeadlessBgfx::ready());
    const test::ProjectFolder folder{"async_broken"};
    test::HeadlessDevice device;
    resources::ResourceManager manager{device};
    JobSystem jobs;
    resources::AsyncModelLoader loader{jobs, manager};

    loader.enqueue(folder.add_text("Assets/broken.glb", "glTF?"), "Assets/broken.glb");
    jobs.wait_idle();

    const auto completed = loader.poll();
    REQUIRE(completed.size() == 1);
    CHECK(completed.front().model.error() == resources::AssetError::Malformed);
    CHECK(loader.in_flight() == 0);
}
