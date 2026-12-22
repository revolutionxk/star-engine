#include <catch2/catch_test_macros.hpp>

#include "platform/sdl/sdl_input.hpp"

using namespace star;
using platform::KeyCode;
using platform::MouseButton;

static SDL_Event key_event(const Uint32 type) {
    SDL_Event event{};
    event.type = type;
    event.key.key = SDLK_W;
    return event;
}

static SDL_Event button_event(const Uint32 type) {
    SDL_Event event{};
    event.type = type;
    event.button.button = SDL_BUTTON_LEFT;
    return event;
}

TEST_CASE("A key is just pressed for the frame that received it", "[platform][input]") {
    platform::sdl::SDLInput input;

    input.begin_frame();
    input.process_event(key_event(SDL_EVENT_KEY_DOWN));
    CHECK(input.is_key_just_pressed(KeyCode::W));
    CHECK(input.is_key_pressed(KeyCode::W));

    input.begin_frame();
    CHECK_FALSE(input.is_key_just_pressed(KeyCode::W));
    CHECK(input.is_key_pressed(KeyCode::W));

    input.process_event(key_event(SDL_EVENT_KEY_UP));
    CHECK(input.is_key_just_released(KeyCode::W));
    CHECK_FALSE(input.is_key_pressed(KeyCode::W));

    input.begin_frame();
    CHECK_FALSE(input.is_key_just_released(KeyCode::W));
}

TEST_CASE("A quick click is seen even when it starts and ends in one frame", "[platform][input]") {
    platform::sdl::SDLInput input;

    input.begin_frame();
    input.process_event(button_event(SDL_EVENT_MOUSE_BUTTON_DOWN));
    input.process_event(button_event(SDL_EVENT_MOUSE_BUTTON_UP));

    CHECK(input.is_mouse_button_just_pressed(MouseButton::Left));
    CHECK(input.is_mouse_button_just_released(MouseButton::Left));
    CHECK_FALSE(input.is_mouse_button_pressed(MouseButton::Left));
}
