#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "helpers/project_folder.hpp"
#include "star/core/json_file.hpp"

using namespace star;

static std::string text_of(const std::filesystem::path& path) {
    const auto bytes = read_file(path);
    REQUIRE(bytes);
    return {bytes->begin(), bytes->end()};
}

TEST_CASE("write_file creates the folders and replaces the whole file", "[core][file]") {
    const test::ProjectFolder folder{"write_file"};
    const auto file = folder.root() / "a/b/notes.txt";

    REQUIRE_FALSE(write_file(file, "a long first version"));
    REQUIRE_FALSE(write_file(file, "second"));

    CHECK(text_of(file) == "second");
    CHECK(std::ranges::distance(std::filesystem::directory_iterator{file.parent_path()}) == 1);
}

TEST_CASE("write_file keeps a linked file linked", "[core][file]") {
    const test::ProjectFolder folder{"write_link"};
    const auto target = folder.add_text("shared/notes.txt", "old");
    const auto link = folder.root() / "notes.txt";
    std::error_code ec;
    std::filesystem::create_symlink(target, link, ec);
    if (ec)
        SKIP("This system does not allow symbolic links");

    REQUIRE_FALSE(write_file(link, "new"));

    CHECK(std::filesystem::is_symlink(link));
    CHECK(text_of(target) == "new");
}

TEST_CASE("write_file reports what stopped it and leaves nothing behind", "[core][file]") {
    const test::ProjectFolder folder{"write_error"};
    const auto blocker = folder.add_text("blocker", "a file, not a folder");
    std::filesystem::create_directories(folder.root() / "busy/inside");

    CHECK(write_file(blocker / "notes.txt", "text"));
    CHECK(write_file(folder.root() / "busy", "text"));
    CHECK_FALSE(std::filesystem::exists(folder.root() / "busy.partial"));
}

TEST_CASE("read_json tells a missing file from a damaged one", "[core][file]") {
    const test::ProjectFolder folder{"read_json"};

    CHECK(read_json(folder.root() / "none.json").error() == JsonError::Unreadable);

    const auto damaged = read_json(folder.add_text("damaged.json", "{\n  \"a\": 1,\n  \"b\": ?\n}"));
    REQUIRE_FALSE(damaged);
    CHECK(damaged.error() == JsonError::Malformed);
    CHECK(damaged.error().detail == "line 3");

    CHECK(read_json(folder.add_text("good.json", R"({"a": 1})")).value()["a"] == 1);
}
