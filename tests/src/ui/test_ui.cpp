#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include <catch2/catch_test_macros.hpp>

#include "helpers/fake_window.hpp"
#include "helpers/headless_device.hpp"
#include "helpers/project_folder.hpp"
#include "platform/sdl/sdl_input.hpp"
#include "star/core/job_system.hpp"
#include "star/ecs/world.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/components/ui_screen.hpp"
#include "star/ui/events.hpp"
#include "star/ui/ui.hpp"

using namespace star;

namespace test {
    class UiFixture {
      public:
        UiFixture() {
            REQUIRE(m_ready);
            m_resources.set_asset_root(m_project.root());
        }

      private:
        bool m_ready{HeadlessBgfx::ready()};
        HeadlessDevice m_device;
        resources::ResourceManager m_resources{m_device};
        JobSystem m_jobs;
        rendering::Renderer m_renderer{m_device, m_resources, m_jobs};

      protected:
        void press(const SDL_Keycode key, const SDL_Keymod modifiers = SDL_KMOD_NONE) {
            SDL_Event event{};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = key;
            event.key.mod = modifiers;
            m_input.process_event(event);
            event.type = SDL_EVENT_KEY_UP;
            m_input.process_event(event);
        }

        void type(const char* text) {
            SDL_Event event{};
            event.type = SDL_EVENT_TEXT_INPUT;
            event.text.text = text;
            m_input.process_event(event);
        }

        void click(const f32 x, const f32 y) {
            SDL_Event event{};
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.x = x;
            event.motion.y = y;
            m_input.process_event(event);
            event = {};
            event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.button = SDL_BUTTON_LEFT;
            m_input.process_event(event);
            event.type = SDL_EVENT_MOUSE_BUTTON_UP;
            m_input.process_event(event);
        }

        Rml::ElementDocument& show(const std::string& body) {
            m_project.add_text(
                "Assets/UI/Test.rml",
                R"(<rml><head><link type="text/rcss" href="/engine/controls.rcss"/><style>)"
                R"(body { font-size: 20dp; } #box { position: absolute; left: 10px; top: 10px; }</style>)"
                "</head><body>" +
                    body + "</body></rml>");
            auto* document = ui.game().open("Assets/UI/Test.rml").value();
            document->Show();
            ui.update();
            return *document;
        }

        ProjectFolder m_project{"ui"};
        platform::sdl::SDLInput m_input;
        FakeWindow m_window;
        ui::Ui ui{m_device, m_resources, m_renderer, m_input, m_window};
    };
} // namespace test

TEST_CASE_METHOD(test::UiFixture, "A click reaches the element under the mouse and nothing else", "[ui]") {
    auto& document = show(R"(<button id="box">Play</button>)");
    int clicks = 0;
    int passed_on = 0;
    m_input.add_mouse_button_listener([&](const platform::MouseButtonEvent&) { return ++passed_on, false; });

    ui::on(*document.GetElementById("box"), "click", [&clicks](Rml::Event&) { ++clicks; });

    click(20.0f, 20.0f);
    CHECK(clicks == 1);
    CHECK(passed_on == 0);

    click(500.0f, 500.0f);
    CHECK(clicks == 1);
    CHECK(passed_on == 2);
}

TEST_CASE_METHOD(test::UiFixture, "Typing goes to the focused field and stays away from the game", "[ui]") {
    auto& document = show(R"(<input id="box" type="text"/>)");
    int keys_for_the_game = 0;
    m_input.add_key_listener([&](const platform::KeyEvent&) { return ++keys_for_the_game, false; });

    press(SDLK_W);
    CHECK(keys_for_the_game == 2);
    CHECK_FALSE(ui.is_using_keyboard());

    click(20.0f, 20.0f);
    CHECK(ui.is_using_keyboard());
    CHECK(m_window.is_typing());
    keys_for_the_game = 0;
    press(SDLK_W);
    type("w");
    CHECK(keys_for_the_game == 0);
    CHECK(document.GetElementById("box")->GetAttribute<Rml::String>("value", "") == "w");
}

TEST_CASE_METHOD(test::UiFixture, "The screens of a scene open, hide and close with their entities", "[ui][scene]") {
    m_project.add_text("Assets/UI/Hud.rml", "<rml><head></head><body><p id=\"title\">Hello</p></body></rml>");
    ecs::World world;
    const auto hud = world.create("Hud").set<components::UiScreen>({.document = "Assets/UI/Hud.rml"});
    world.create("Broken").set<components::UiScreen>({.document = "Assets/UI/Missing.rml"});

    ui.show_screens_of(&world);
    const auto* document = ui.game().document("Assets/UI/Hud.rml");
    REQUIRE(document);
    CHECK(document->IsVisible());
    CHECK(ui.game().document("Assets/UI/Missing.rml") == nullptr);

    hud.set<components::UiScreen>({.document = "Assets/UI/Hud.rml", .visible = false});
    ui.show_screens_of(&world);
    CHECK_FALSE(document->IsVisible());

    hud.destroy();
    ui.show_screens_of(&world);
    CHECK(ui.game().document("Assets/UI/Hud.rml") == nullptr);
}

TEST_CASE_METHOD(test::UiFixture, "Reloading shows the edited file and survives a broken one", "[ui]") {
    show(R"(<p id="box">before</p>)");
    auto& canvas = ui.game();
    show(R"(<p id="box">after</p>)");
    CHECK(canvas.document("Assets/UI/Test.rml")->GetElementById("box")->GetInnerRML() == "before");

    canvas.reload();
    CHECK(canvas.document("Assets/UI/Test.rml")->GetElementById("box")->GetInnerRML() == "after");
    CHECK(canvas.document("Assets/UI/Test.rml")->IsVisible());

    std::filesystem::remove(m_project.root() / "Assets/UI/Test.rml");
    canvas.reload();
    REQUIRE(canvas.document("Assets/UI/Test.rml"));
    CHECK(canvas.document("Assets/UI/Test.rml")->GetElementById("box")->GetInnerRML() == "after");
}

TEST_CASE_METHOD(test::UiFixture, "Opening a screen that does not exist says so", "[ui]") {
    const auto opened = ui.game().open("Assets/UI/None.rml");
    REQUIRE_FALSE(opened);
    CHECK(opened.error() == ui::UiError::NotFound);
    CHECK(opened.error().subject == "Assets/UI/None.rml");
}
