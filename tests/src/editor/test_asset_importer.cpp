#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "core/asset_importer.hpp"
#include "helpers/project_folder.hpp"
#include "star/core/file.hpp"
#include "star/project/project.hpp"
#include "star/resources/import/gltf_importer.hpp"

using namespace star;

namespace {
    constexpr const char* TRIANGLE = R"({
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"mesh": 0}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "material": 0}]}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3",
                       "min": [0, 0, 0], "max": [0, 0, 0]}],
        "bufferViews": [{"buffer": 0, "byteLength": 36}],
        "buffers": [{"uri": "robot.bin", "byteLength": 36}],
        "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
        "textures": [{"source": 0}],
        "images": [{"uri": "textures/base%20color.tga"}, {"uri": "data:image/png;base64,AAAA"}]
    })";

    project::Project project_in(const test::ProjectFolder& folder) {
        return *project::Project::create(folder.root(), "Game");
    }

    std::optional<std::string> import_model(const project::Project& project, const std::filesystem::path& source) {
        const auto dependencies = resources::gltf_dependencies(source);
        const auto name = dependencies ? editor::import_asset(project, source, project::layout::MODELS, *dependencies)
                                       : fail(editor::ImportError::SourceMissing);
        return name ? std::optional{*name} : std::nullopt;
    }

    std::size_t files_in(const std::filesystem::path& folder) {
        std::size_t count = 0;
        for (const auto& entry : std::filesystem::recursive_directory_iterator{folder})
            count += entry.is_regular_file() ? 1 : 0;
        return count;
    }
} // namespace

TEST_CASE("Importing a model copies it into the project", "[editor][import]") {
    const test::ProjectFolder folder{"import_copy"};
    const auto project = project_in(folder);
    const auto source = folder.add_model("test_cube.glb", "Downloads/robot.glb");

    const auto name = import_model(project, source);

    REQUIRE(name == "Assets/Models/robot/robot.glb");
    CHECK(read_file(project.root() / *name) == read_file(source));
}

TEST_CASE("Importing a glTF brings its buffers and images along", "[editor][import]") {
    const test::ProjectFolder folder{"import_gltf"};
    const auto project = project_in(folder);
    const auto source = folder.add_text("Downloads/robot.gltf", TRIANGLE);
    folder.add_text("Downloads/robot.bin", std::string(36, '\0'));
    folder.add_image("Downloads/textures/base color.tga");

    const auto name = import_model(project, source);

    REQUIRE(name == "Assets/Models/robot/robot.gltf");
    const auto model = resources::parse_gltf(project.root() / *name, *name);
    REQUIRE(model);
    CHECK(model->meshes.size() == 1);
    CHECK(model->textures.size() == 1);
    CHECK(files_in(project.root() / "Assets/Models") == 3);
}

TEST_CASE("Importing a glTF with a missing image still brings the rest", "[editor][import]") {
    const test::ProjectFolder folder{"import_missing_image"};
    const auto project = project_in(folder);
    const auto source = folder.add_text("Downloads/robot.gltf", TRIANGLE);
    folder.add_text("Downloads/robot.bin", std::string(36, '\0'));

    const auto name = import_model(project, source);

    REQUIRE(name.has_value());
    CHECK(files_in(project.root() / "Assets/Models") == 2);
}

TEST_CASE("Importing the same file again reuses the copy", "[editor][import]") {
    const test::ProjectFolder folder{"import_again"};
    const auto project = project_in(folder);
    const auto source = folder.add_model("test_cube.glb", "Downloads/robot.glb");

    const auto first = import_model(project, source);

    CHECK(import_model(project, source) == first);
    CHECK(files_in(project.root() / "Assets/Models") == 1);
}

TEST_CASE("Importing another file with a taken name keeps both", "[editor][import]") {
    const test::ProjectFolder folder{"import_taken"};
    const auto project = project_in(folder);
    const auto cube = folder.add_model("test_cube.glb", "Downloads/a/robot.glb");
    const auto textured = folder.add_model("test_textured.glb", "Downloads/b/robot.glb");

    const auto first = import_model(project, cube);
    const auto second = import_model(project, textured);

    REQUIRE(first == "Assets/Models/robot/robot.glb");
    REQUIRE(second == "Assets/Models/robot_2/robot.glb");
    CHECK(read_file(project.root() / *first) == read_file(cube));
    CHECK(read_file(project.root() / *second) == read_file(textured));
}

TEST_CASE("A file already in the project is used where it is", "[editor][import]") {
    const test::ProjectFolder folder{"import_inside"};
    const auto project = project_in(folder);
    const auto source = folder.add_model("test_cube.glb", "Game/Assets/Props/robot.glb");

    CHECK(import_model(project, source) == "Assets/Props/robot.glb");
    CHECK_FALSE(std::filesystem::exists(project.root() / "Assets/Models"));
}

TEST_CASE("A model name cannot hold the part separator", "[editor][import]") {
    const test::ProjectFolder folder{"import_separator"};
    const auto project = project_in(folder);

    CHECK(import_model(project, folder.add_model("test_cube.glb", "Downloads/robot#2.glb")) ==
          "Assets/Models/robot_2/robot_2.glb");
    CHECK(import_model(project, folder.add_model("test_cube.glb", "Game/Assets/Props/lamp#1.glb")) ==
          "Assets/Models/lamp_1/lamp_1.glb");
}

TEST_CASE("A model that cannot be brought whole leaves nothing behind", "[editor][import]") {
    const test::ProjectFolder folder{"import_refused"};
    const auto project = project_in(folder);

    CHECK_FALSE(import_model(project, folder.add_text("Downloads/broken.glb", "not a model")).has_value());
    CHECK_FALSE(import_model(project, folder.root() / "Downloads/missing.glb").has_value());

    std::string outside{TRIANGLE};
    outside.replace(outside.find("textures/base"), 13, "../other/base");
    CHECK_FALSE(import_model(project, folder.add_text("Downloads/outside.gltf", outside)).has_value());

    CHECK_FALSE(std::filesystem::exists(project.root() / "Assets/Models"));
}
