#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "star/scene/scene_manager.hpp"

using namespace star;

TEST_CASE("The active scene is announced every time it changes", "[scene][manager]") {
    scene::SceneManager scenes;
    std::vector<std::string> announced;
    scenes.on_active_scene_changed(
        [&](const scene::Scene* scene) { announced.push_back(scene ? scene->name() : "none"); });

    const auto& first = scenes.create_scene("First");
    auto& second = scenes.create_scene("Second");
    CHECK(scenes.active_scene() == &first);
    CHECK(announced == std::vector<std::string>{"First"});

    CHECK(scenes.set_active_scene("Second"));
    CHECK(scenes.set_active_scene("Second"));
    CHECK(scenes.active_scene() == &second);
    CHECK(announced == std::vector<std::string>{"First", "Second"});

    CHECK_FALSE(scenes.set_active_scene("Third"));
    CHECK(scenes.active_scene() == &second);

    scenes.destroy_scene("First");
    CHECK(scenes.active_scene() == &second);
    scenes.destroy_scene("Second");
    CHECK(scenes.active_scene() == nullptr);
    CHECK(announced == std::vector<std::string>{"First", "Second", "none"});
}

TEST_CASE("Creating a scene twice returns the one that exists", "[scene][manager]") {
    scene::SceneManager scenes;
    auto& scene = scenes.create_scene("Main");
    scene.create_entity("Kept");

    CHECK(&scenes.create_scene("Main") == &scene);
    CHECK(scene.find_entity("Kept").is_valid());
    CHECK(scenes.scene("Main") == &scene);
    CHECK(scenes.scene("Other") == nullptr);
}
