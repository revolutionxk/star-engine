#include <algorithm>
#include <chrono>

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include <catch2/catch_test_macros.hpp>

#include "helpers/ui_fixture.hpp"
#include "star/ecs/world.hpp"
#include "star/ui/components/ui_screen.hpp"
#include "star/ui/dom.hpp"

using namespace star;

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

TEST_CASE_METHOD(test::UiFixture, "An entrance plays once, not every time the style changes", "[ui]") {
    auto& document = show(R"(<button id="box">Play</button>)",
                          "<style>#box { --short: 0.03s; animation: var(--short) cubic-out 1 fade; } "
                          "#box.still { animation: none; }</style>");
    auto& box = *document.GetElementById("box");
    const auto finish = [&] {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (box.GetComputedValues().opacity() < 1.0f && std::chrono::steady_clock::now() < end)
            ui.update();
        return box.GetComputedValues().opacity();
    };
    CHECK(box.GetComputedValues().opacity() < 1.0f);
    REQUIRE(finish() == 1.0f);

    move(20.0f, 20.0f);
    settle();
    CHECK(box.IsPseudoClassSet("hover"));
    CHECK(box.GetComputedValues().opacity() == 1.0f);

    box.SetClass("still", true);
    settle();
    box.SetClass("still", false);
    settle();
    CHECK(box.GetComputedValues().opacity() < 1.0f);
    CHECK(finish() == 1.0f);
}

TEST_CASE_METHOD(test::UiFixture, "A transition runs when its time comes from a variable", "[ui]") {
    auto& document = show(R"(<div id="box">Play</div>)",
                          "<style>#box { --short: 0.05s; opacity: 1; transition: opacity var(--short) cubic-out; } "
                          "#box.away { opacity: 0; }</style>");
    auto& box = *document.GetElementById("box");
    settle();
    box.SetClass("away", true);
    ui.update();
    const f32 at_first = box.GetComputedValues().opacity();
    CHECK(at_first > 0.0f);

    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (box.GetComputedValues().opacity() > 0.0f && std::chrono::steady_clock::now() < end)
        ui.update();
    CHECK(box.GetComputedValues().opacity() == 0.0f);
}

TEST_CASE_METHOD(test::UiFixture, "A color fades in from nothing without passing through black", "[ui]") {
    auto& document =
        show(R"(<div id="box">Play</div>)",
             "<style>#box { background-color: transparent; transition: background-color 0.05s cubic-out; } "
             "#box.lit { background-color: #ffffff; }</style>");
    auto& box = *document.GetElementById("box");
    settle();
    box.SetClass("lit", true);

    int darkest = 255;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    for (int alpha = 0; alpha < 255 && std::chrono::steady_clock::now() < end;) {
        ui.update();
        const auto color = box.GetComputedValues().background_color();
        alpha = color.alpha;
        if (alpha > 0)
            darkest = std::min(darkest, static_cast<int>(color.red));
    }
    CHECK(box.GetComputedValues().background_color().alpha == 255);
    CHECK(darkest > 250);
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
