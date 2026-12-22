#include <algorithm>
#include <fstream>
#include <sstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "helpers/project_folder.hpp"
#include "star/core/platform.hpp"
#include "star/publish/game_exporter.hpp"
#include "star/runtime/game.hpp"
#include "star/utils/file_utils.hpp"

using namespace star;

namespace {
    struct ExportFixture {
        explicit ExportFixture(const std::string& name, const std::string& title = "Game")
            : folder(name), project(*project::Project::create(folder.root(), title)) {
            folder.add_text(title + "/" + project.default_scene(), R"({"entities": []})");
            for (const auto system : publish::SYSTEMS)
                folder.add_text(player_name(system), "player");
        }

        [[nodiscard]] std::string player_name(const publish::System system) const {
            return publish::player_file("players", system).generic_string();
        }

        [[nodiscard]] auto run(const publish::System system) const {
            return publish::export_game(project, system, folder.root() / "players");
        }

        test::ProjectFolder folder;
        project::Project project;
    };

    std::string text_of(const std::filesystem::path& file) {
        std::ostringstream text;
        text << std::ifstream{file, std::ios::binary}.rdbuf();
        return text.str();
    }

    bool is_executable(const std::filesystem::path& file) {
        using std::filesystem::perms;
        return (std::filesystem::status(file).permissions() & perms::owner_exec) != perms::none;
    }
} // namespace

TEST_CASE("A Windows or Linux game is a folder with the player and the pack", "[publish][export]") {
    const ExportFixture fixture{"export_folder"};
    const auto [system, folder, executable] = GENERATE(std::tuple{publish::System::Windows, "windows", "Game.exe"},
                                                       std::tuple{publish::System::Linux, "linux", "Game"});

    const auto game = fixture.run(system);

    REQUIRE(game.has_value());
    CHECK(game->location == fixture.project.root() / "Builds" / folder / "Game");
    CHECK(text_of(game->location / executable) == "player");
    CHECK(is_executable(game->location / executable));
    CHECK(runtime::Game::open(game->location / runtime::PACK_FILE).has_value());
    CHECK(game->is_signed);
}

TEST_CASE("A macOS game is an application bundle", "[publish][export]") {
    const ExportFixture fixture{"export_bundle", "Tom & Jerry"};

    const auto game = fixture.run(publish::System::MacOS);

    REQUIRE(game.has_value());
    CHECK(game->location == fixture.project.root() / "Builds" / "macos" / "Tom & Jerry.app");
    const auto contents = game->location / "Contents";
    CHECK(is_executable(contents / "MacOS" / "Tom & Jerry"));
    CHECK(runtime::Game::open(contents / "Resources" / runtime::PACK_FILE).has_value());

    const auto info = text_of(contents / "Info.plist");
    CHECK(info.contains("<key>CFBundleExecutable</key>\n    <string>Tom &amp; Jerry</string>"));
    CHECK(info.contains("<string>com.starengine.tom---jerry</string>"));

#ifdef STAR_PLATFORM_MACOS
    CHECK(game->is_signed);
    CHECK(std::filesystem::exists(contents / "_CodeSignature" / "CodeResources"));
#else
    CHECK_FALSE(game->is_signed);
#endif
}

TEST_CASE("Exporting again updates the game and keeps other files", "[publish][export]") {
    const ExportFixture fixture{"export_again"};
    const auto first = fixture.run(publish::System::Linux);
    REQUIRE(first.has_value());
    std::ofstream{first->location / "README.txt"} << "mine";
    fixture.folder.add_text(fixture.player_name(publish::System::Linux), "newer player");

    const auto second = fixture.run(publish::System::Linux);

    REQUIRE(second.has_value());
    CHECK(second->location == first->location);
    CHECK(text_of(second->location / "Game") == "newer player");
    CHECK(text_of(second->location / "README.txt") == "mine");
    CHECK(std::ranges::distance(std::filesystem::directory_iterator{second->location}) == 3);
}

TEST_CASE("A game is not exported without a player or a scene", "[publish][export]") {
    const ExportFixture fixture{"export_refused"};

    SECTION("no player for the system") {
        std::filesystem::remove(fixture.folder.root() / fixture.player_name(publish::System::Linux));
        CHECK((fixture.run(publish::System::Linux) == std::unexpected(publish::ExportError::PlayerMissing)));
    }

    SECTION("no saved scene") {
        std::filesystem::remove(fixture.project.resolve(fixture.project.default_scene()));
        CHECK((fixture.run(publish::System::Linux) == std::unexpected(publish::ExportError::SceneMissing)));
    }

    CHECK_FALSE(std::filesystem::exists(fixture.project.root() / "Builds" / "linux" / "Game" / "Game"));
}

TEST_CASE("File names are valid on every system", "[publish][export]") {
    CHECK(publish::file_name_for("Space Miner 2") == "Space Miner 2");
    CHECK(publish::file_name_for("Who: me?") == "Who_ me_");
    CHECK(publish::file_name_for("a/b\\c") == "a_b_c");
    CHECK(publish::file_name_for("The End...") == "The End");
    CHECK(publish::file_name_for("Ação") == "Ação");
    CHECK(publish::file_name_for("...") == "Game");
    CHECK(publish::file_name_for("Aux") == "_Aux");
    CHECK(publish::file_name_for("com1.2") == "_com1.2");
    CHECK(publish::file_name_for("Console") == "Console");
    CHECK(publish::file_name_for("Comet") == "Comet");
}
