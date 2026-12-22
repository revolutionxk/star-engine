#include <catch2/catch_test_macros.hpp>

#include "core/preferences.hpp"
#include "helpers/project_folder.hpp"

using namespace star::editor;

TEST_CASE("Preferences come back from their file", "[editor][preferences]") {
    const test::ProjectFolder folder{"preferences"};
    const auto file = folder.root() / "editor.json";
    Preferences preferences;
    preferences.theme = "nebula";
    preferences.zoom = 1.25f;
    preferences.show_grid = false;
    preferences.layout = {{"sizes", {{"left", 300.0}}}};
    preferences.own_layout = {{"tree", {{"tabs", {"Scene"}}}}};
    preferences.save(file);

    const auto loaded = Preferences::load(file);
    CHECK(loaded.theme == "nebula");
    CHECK(loaded.zoom == 1.25f);
    CHECK_FALSE(loaded.show_grid);
    CHECK(loaded.layout == preferences.layout);
    CHECK(loaded.own_layout == preferences.own_layout);
}

TEST_CASE("Preferences ignore values of the wrong kind", "[editor][preferences]") {
    const test::ProjectFolder folder{"preferences"};
    const auto file = folder.add_text("editor.json", R"({"theme": 3, "zoom": "big", "reduce_motion": true})");
    const auto loaded = Preferences::load(file);
    CHECK(loaded.theme == "system");
    CHECK(loaded.zoom == 1.0f);
    CHECK(loaded.reduce_motion);
    CHECK(Preferences::load(folder.root() / "missing.json").theme == "system");
}
