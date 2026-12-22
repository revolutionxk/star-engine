#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "star/application/command_line_args.hpp"

using namespace star::application;

TEST_CASE("CommandLineArgs - empty by default", "[application][args]") {
    CommandLineArgs args;
    REQUIRE(args.all().empty());
    REQUIRE(args.all().size() == 0u);
    REQUIRE(args.positional().empty());
    REQUIRE(args.executable_path().empty());
}

TEST_CASE("CommandLineArgs - executable path is extracted from argv[0]", "[application][args]") {
    const char* argv[] = {"my_engine"};
    const CommandLineArgs args(1, argv);
    REQUIRE(args.executable_path() == "my_engine");
    REQUIRE(args.all().empty());
}

TEST_CASE("CommandLineArgs - double-dash flags are recognized", "[application][args]") {
    const char* argv[] = {"app", "--verbose", "--debug"};
    CommandLineArgs args(3, argv);
    REQUIRE(args.has_flag("verbose"));
    REQUIRE(args.has_flag("debug"));
    REQUIRE_FALSE(args.has_flag("release"));
}

TEST_CASE("CommandLineArgs - single-dash flags are recognized", "[application][args]") {
    const char* argv[] = {"app", "-v", "-d"};
    const CommandLineArgs args(3, argv);
    REQUIRE(args.has_flag("v"));
    REQUIRE(args.has_flag("d"));
}

TEST_CASE("CommandLineArgs - querying a missing flag returns false", "[application][args]") {
    const char* argv[] = {"app"};
    const CommandLineArgs args(1, argv);
    REQUIRE_FALSE(args.has_flag("nonexistent"));
}

TEST_CASE("CommandLineArgs - key=value pairs are parsed", "[application][args]") {
    const char* argv[] = {"app", "--width=1920", "--height=1080"};
    const CommandLineArgs args(3, argv);
    REQUIRE(args.value("width", "") == "1920");
    REQUIRE(args.value("height", "") == "1080");
}

TEST_CASE("CommandLineArgs - key followed by value (space-separated)", "[application][args]") {
    const char* argv[] = {"app", "--scene", "main_scene"};
    const CommandLineArgs args(3, argv);
    REQUIRE(args.value("scene", "") == "main_scene");
}

TEST_CASE("CommandLineArgs - missing key returns default value", "[application][args]") {
    const char* argv[] = {"app"};
    const CommandLineArgs args(1, argv);
    REQUIRE(args.value("missing", "default") == "default");
}

TEST_CASE("CommandLineArgs - an integer is read", "[application][args]") {
    const char* argv[] = {"app", "--samples=8"};
    const CommandLineArgs args(2, argv);
    REQUIRE(args.value("samples", 0) == 8);
}

TEST_CASE("CommandLineArgs - int value returns default for missing key", "[application][args]") {
    const char* argv[] = {"app"};
    const CommandLineArgs args(1, argv);
    REQUIRE(args.value("missing", 42) == 42);
}

TEST_CASE("CommandLineArgs - a number is read", "[application][args]") {
    const char* argv[] = {"app", "--scale=2.5"};
    const CommandLineArgs args(2, argv);
    REQUIRE(args.value("scale", 0.0f) == Catch::Approx(2.5f));
}

TEST_CASE("CommandLineArgs - float value returns default for missing key", "[application][args]") {
    const char* argv[] = {"app"};
    const CommandLineArgs args(1, argv);
    REQUIRE(args.value("missing", 1.0f) == Catch::Approx(1.0f));
}

TEST_CASE("CommandLineArgs - bool value recognizes true values", "[application][args]") {
    SECTION("true") {
        const char* argv[] = {"app", "--flag=true"};
        const CommandLineArgs args(2, argv);
        REQUIRE(args.value("flag", false));
    }
    SECTION("1") {
        const char* argv[] = {"app", "--flag=1"};
        const CommandLineArgs args(2, argv);
        REQUIRE(args.value("flag", false));
    }
    SECTION("yes") {
        const char* argv[] = {"app", "--flag=yes"};
        const CommandLineArgs args(2, argv);
        REQUIRE(args.value("flag", false));
    }
    SECTION("on") {
        const char* argv[] = {"app", "--flag=on"};
        const CommandLineArgs args(2, argv);
        REQUIRE(args.value("flag", false));
    }
}

TEST_CASE("CommandLineArgs - bool value recognizes false values", "[application][args]") {
    SECTION("false") {
        const char* argv[] = {"app", "--flag=false"};
        const CommandLineArgs args(2, argv);
        REQUIRE_FALSE(args.value("flag", true));
    }
    SECTION("0") {
        const char* argv[] = {"app", "--flag=0"};
        const CommandLineArgs args(2, argv);
        REQUIRE_FALSE(args.value("flag", true));
    }
    SECTION("no") {
        const char* argv[] = {"app", "--flag=no"};
        const CommandLineArgs args(2, argv);
        REQUIRE_FALSE(args.value("flag", true));
    }
    SECTION("off") {
        const char* argv[] = {"app", "--flag=off"};
        const CommandLineArgs args(2, argv);
        REQUIRE_FALSE(args.value("flag", true));
    }
}

TEST_CASE("CommandLineArgs - bool value returns default for missing key", "[application][args]") {
    const char* argv[] = {"app"};
    const CommandLineArgs args(1, argv);
    REQUIRE(args.value("missing", true) == true);
    REQUIRE(args.value("missing", false) == false);
}

TEST_CASE("CommandLineArgs - positional arguments are collected", "[application][args]") {
    const char* argv[] = {"app", "file1.txt", "file2.txt"};
    const CommandLineArgs args(3, argv);
    const auto& pos = args.positional();
    REQUIRE(pos.size() == 2u);
    REQUIRE(pos[0] == "file1.txt");
    REQUIRE(pos[1] == "file2.txt");
}

TEST_CASE("CommandLineArgs - all() contains all non-exe args", "[application][args]") {
    const char* argv[] = {"app", "--verbose", "scene.json"};
    const CommandLineArgs args(3, argv);
    REQUIRE(args.all().size() == 2u);
    REQUIRE(args.all().size() == 2u);
}

TEST_CASE("CommandLineArgs - mixed flags, key-values, and positionals", "[application][args]") {
    const char* argv[] = {"app", "--verbose", "--width=1920", "scene.json"};
    const CommandLineArgs args(4, argv);

    REQUIRE(args.has_flag("verbose"));
    REQUIRE(args.value("width", "") == "1920");
    REQUIRE(args.positional().size() == 1u);
    REQUIRE(args.positional()[0] == "scene.json");
}

TEST_CASE("CommandLineArgs - negative numeric values are treated as values, not options", "[application][args]") {
    SECTION("negative integer") {
        const char* argv[] = {"app", "--speed", "-5"};
        const CommandLineArgs args(3, argv);
        REQUIRE(args.value("speed", "") == "-5");
        REQUIRE(args.value("speed", 0) == -5);
        REQUIRE(args.positional().empty());
    }
    SECTION("negative float") {
        const char* argv[] = {"app", "--offset", "-2.5"};
        const CommandLineArgs args(3, argv);
        REQUIRE(args.value("offset", 0.0f) == Catch::Approx(-2.5f));
    }
}

TEST_CASE("CommandLineArgs - a following option is not swallowed as a value", "[application][args]") {
    const char* argv[] = {"app", "--mode", "--fast"};
    const CommandLineArgs args(3, argv);
    REQUIRE(args.has_flag("mode"));
    REQUIRE(args.has_flag("fast"));
    REQUIRE(args.value("mode", "none") == "none");
}

TEST_CASE("CommandLineArgs - parse clears previous state", "[application][args]") {
    const char* argv1[] = {"app", "--a"};
    const char* argv2[] = {"app", "--b"};

    CommandLineArgs args(2, argv1);
    REQUIRE(args.has_flag("a"));

    args.parse(2, argv2);
    REQUIRE_FALSE(args.has_flag("a"));
    REQUIRE(args.has_flag("b"));
}

TEST_CASE("CommandLineArgs - a value of the wrong type gives the fallback", "[application][args]") {
    const char* argv[] = {"app", "--samples=8x", "--scale=big", "--flag=maybe"};
    const CommandLineArgs args(4, argv);
    CHECK(args.value("samples", 4) == 4);
    CHECK(args.value("scale", 1.5f) == 1.5f);
    CHECK(args.value("flag", true));
}

TEST_CASE("CommandLineArgs - a bare flag is a true value", "[application][args]") {
    const char* argv[] = {"app", "--fullscreen"};
    const CommandLineArgs args(2, argv);
    CHECK(args.value("fullscreen", false));
}
