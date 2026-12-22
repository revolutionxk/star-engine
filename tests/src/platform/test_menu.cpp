#include <catch2/catch_test_macros.hpp>

#include "helpers/fake_window.hpp"
#include "star/platform/menu.hpp"

using namespace star;
using platform::KeyCode;

static platform::KeyEvent press(const KeyCode key, const bool command = false, const bool shift = false) {
    return {.key = key,
            .action = platform::InputAction::Press,
            .ctrl_pressed = false,
            .alt_pressed = false,
            .shift_pressed = shift,
            .command_pressed = command};
}

TEST_CASE("A shortcut only matches its exact modifiers", "[platform][menu]") {
    const platform::Shortcut undo{.key = KeyCode::Z, .command = true};
    CHECK(undo.matches(press(KeyCode::Z, true)));
    CHECK_FALSE(undo.matches(press(KeyCode::Z)));
    CHECK_FALSE(undo.matches(press(KeyCode::Z, true, true)));
    CHECK_FALSE(platform::Shortcut{}.matches(press(KeyCode::Unknown)));
}

TEST_CASE("A shortcut is written the way a menu shows it", "[platform][menu]") {
    CHECK(platform::describe({}).empty());
    CHECK(platform::describe({.key = KeyCode::F5}) == "F5");
    CHECK(platform::describe({.key = KeyCode::Delete}) == "Del");
    CHECK(platform::describe({.key = KeyCode::Z, .command = true, .shift = true}).ends_with(" Shift Z"));
}

TEST_CASE("A shortcut finds enabled items at any depth", "[platform][menu]") {
    const std::vector<platform::MenuItem> items{
        {.label = "Off", .shortcut = {.key = KeyCode::S, .command = true}, .enabled = false},
        {.label = "More", .items = {{.label = "Inner", .shortcut = {.key = KeyCode::S, .command = true}}}},
    };
    const auto* found = platform::find_shortcut(items, press(KeyCode::S, true));
    REQUIRE(found);
    CHECK(found->label == "Inner");
    CHECK_FALSE(platform::find_shortcut(items, press(KeyCode::S)));
}

TEST_CASE("A window closes only when its owner agrees", "[platform][window]") {
    test::FakeWindow window;
    bool can_close = false;
    window.set_close_callback([&can_close] { return can_close; });
    window.request_close();
    CHECK(window.is_open());
    can_close = true;
    window.request_close();
    CHECK_FALSE(window.is_open());
}
