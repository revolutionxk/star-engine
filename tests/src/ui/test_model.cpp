#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "helpers/ui_fixture.hpp"
#include "star/rendering/components/light.hpp"
#include "star/ui/dom.hpp"
#include "star/ui/model.hpp"
#include "star/ui/rows.hpp"

using namespace star;

namespace test {
    struct Weapon {
        std::string name;
        int ammo{0};

        bool operator==(const Weapon&) const = default;

        static void describe(auto&& member) {
            member("name", &Weapon::name);
            member("ammo", &Weapon::ammo);
        }
    };
} // namespace test

TEST_CASE_METHOD(test::UiFixture, "A screen follows the values of its model", "[ui][model]") {
    ui::Value<int> health{100};
    auto& model = ui.game().create_model("hud");
    model.show("health", health);
    auto& document = show(R"rml(<div data-model="hud"><p id="health">{{health}} HP</p></div>)rml");
    const auto text = [&] { return document.GetElementById("health")->GetInnerRML(); };
    REQUIRE(text() == "100 HP");

    health = 40;
    ui.update();
    REQUIRE(text() == "40 HP");
}

TEST_CASE_METHOD(test::UiFixture, "A list of structs repeats its template", "[ui][model]") {
    ui::Value<std::vector<test::Weapon>> weapons;
    auto& model = ui.game().create_model("bag");
    model.show("weapons", weapons);
    auto& document = show(
        R"rml(<div id="bag" data-model="bag"><p data-for="weapon : weapons" data-attr-ammo="weapon.ammo">{{weapon.name}} {{weapon.ammo}}</p></div>)rml");
    auto* bag = document.GetElementById("bag");

    weapons = {{"Laser", 12}, {"Hook", 1}};
    ui.update();
    REQUIRE(bag->GetNumChildren() == 3);
    REQUIRE(bag->GetChild(1)->GetInnerRML() == "Hook 1");

    weapons = {{"Hook", 0}};
    ui.update();
    REQUIRE(warnings() == 0);
    REQUIRE(bag->GetNumChildren() == 2);
    REQUIRE(bag->GetChild(0)->GetInnerRML() == "Hook 0");
}

TEST_CASE_METHOD(test::UiFixture, "A reflected component can be shown as it is", "[ui][model]") {
    components::Light light;
    light.intensity = 3.0f;
    auto& model = ui.game().create_model("lamp");
    model.show("light", light);
    auto& document = show(R"rml(<div data-model="lamp"><p id="power">{{light.intensity}}</p></div>)rml");
    REQUIRE(document.GetElementById("power")->GetInnerRML() == "3");
}

TEST_CASE_METHOD(test::UiFixture, "An action receives its arguments with their types", "[ui][model]") {
    std::string bought;
    int price = 0;
    auto& model = ui.game().create_model("shop");
    model.on("buy", [&](const std::string& name, const int cost) {
        bought = name;
        price = cost;
    });
    auto& document =
        show(R"rml(<button id="box" data-model="shop" data-event-click="buy('Laser', 250)">Buy</button>)rml");
    document.GetElementById("box")->Click();
    REQUIRE(bought == "Laser");
    REQUIRE(price == 250);
}

TEST_CASE_METHOD(test::UiFixture, "A value can be removed before the canvas", "[ui][model]") {
    ui::Value<int> kept{1};
    ui.game().create_model("first").show("value", kept);
    show(R"rml(<p data-model="first">{{value}}</p>)rml");
    ui.game().remove_model("first");
    ui.update();
    ui.game().create_model("first").show("value", kept);
    kept = 2;
    ui.update();
    REQUIRE(*kept == 2);
}

TEST_CASE_METHOD(test::UiFixture, "Dragging a number changes the bound value inside its limits", "[ui][elements]") {
    ui::Value<f32> volume{0.5f};
    int commits = 0;
    auto& model = ui.game().create_model("sound");
    model.show("volume", volume);
    model.on("save", [&commits] { ++commits; });
    show(R"rml(<div data-model="sound"><number id="box" style="width: 100px;" min="0" max="1" step="0.01")rml"
         R"rml( data-value="volume" data-event-commit="save()"/></div>)rml");

    const f32 moved = 10.0f / ui.game().context().GetDensityIndependentPixelRatio() * 0.01f;
    drag({40.0f, 20.0f}, {50.0f, 20.0f});
    REQUIRE(*volume == Catch::Approx(0.5f + moved).margin(0.02));
    REQUIRE(commits == 1);

    drag({40.0f, 20.0f}, {400.0f, 20.0f});
    REQUIRE(*volume == 1.0f);
}

TEST_CASE_METHOD(test::UiFixture, "A click on a number lets the user type it", "[ui][elements]") {
    ui::Value<f32> volume{0.5f};
    auto& model = ui.game().create_model("sound");
    model.show("volume", volume);
    show(R"rml(<div data-model="sound"><number id="box" style="width: 100px;" data-value="volume"/></div>)rml");

    click(40.0f, 20.0f);
    ui.update();
    type("2.25");
    press(SDLK_RETURN);
    ui.update();
    REQUIRE(*volume == 2.25f);

    click(40.0f, 20.0f);
    ui.update();
    type("9");
    press(SDLK_ESCAPE);
    ui.update();
    REQUIRE(*volume == 2.25f);
}

TEST_CASE_METHOD(test::UiFixture, "A switch flips the bound value", "[ui][elements]") {
    ui::Value<bool> is_on{false};
    auto& model = ui.game().create_model("options");
    model.show("is_on", is_on);
    auto& document = show(R"rml(<div data-model="options"><switch id="box" data-checked="is_on"/></div>)rml");
    auto* element = document.GetElementById("box");

    click(20.0f, 16.0f);
    REQUIRE(*is_on);
    is_on = false;
    ui.update();
    REQUIRE_FALSE(element->IsPseudoClassSet("checked"));
}

TEST_CASE_METHOD(test::UiFixture, "A pad reports the place under the mouse from zero to one", "[ui][elements]") {
    Vector2 place;
    auto& model = ui.game().create_model("map");
    model.on("go", [&place](const f32 x, const f32 y) { place = {x, y}; });
    show(R"rml(<div data-model="map"><pad id="box" style="width: 200px; height: 100px;")rml"
         R"rml( data-event-change="go(ev.x, ev.y)"/></div>)rml");
    click(60.0f, 60.0f);
    REQUIRE(place.x == Catch::Approx(0.25f));
    REQUIRE(place.y == Catch::Approx(0.5f));
}

TEST_CASE_METHOD(test::UiFixture, "A long list only builds the rows on screen", "[ui][elements]") {
    ui::Rows<test::Weapon> rows;
    auto& model = ui.game().create_model("log");
    rows.show_in(model, "rows");
    auto& document = show(
        R"rml(<div data-model="log"><rows id="box" row="20" style="width: 200px; height: 100px;" data-attr-count="rows_count")rml"
        R"rml( data-attr-reveal="rows_target" data-event-range="rows_scrolled(ev.first, ev.visible)">)rml"
        R"rml(<p data-for="row, i : rows" data-class-wanted="row.ammo == 3000" style="position: absolute;" data-style-top="(rows_first + i) * 20 + 'dp'">{{row.name}}</p>)rml"
        "</rows></div>");
    auto* list = document.GetElementById("box");

    std::vector<test::Weapon> many;
    for (int i = 0; i < 5000; ++i)
        many.push_back({"Row " + std::to_string(i), i});
    rows.set(many);
    settle();
    REQUIRE(list->GetNumChildren() < 16);
    REQUIRE(list->GetChild(1)->GetInnerRML() == "Row 0");

    rows.scroll_to(3000);
    settle();
    REQUIRE(list->QuerySelector(".wanted")->GetInnerRML() == "Row 3000");
}

TEST_CASE_METHOD(test::UiFixture, "A list that sticks to its end follows new rows until someone scrolls up",
                 "[ui][elements]") {
    ui::Rows<test::Weapon> rows;
    auto& model = ui.game().create_model("log");
    rows.show_in(model, "rows");
    ui.game().context().ActivateTheme("still", true);
    auto& list =
        *show(R"rml(<div data-model="log"><rows id="box" row="20" stick="end" style="width: 200px; height: 100px;")rml"
              R"rml( data-attr-count="rows_count" data-attr-reveal="rows_target"></rows></div>)rml")
             .GetElementById("box");
    const auto grow = [&](const std::size_t count) {
        rows.set(std::vector<test::Weapon>(count));
        settle();
    };
    const auto end = [&list] { return list.GetScrollHeight() - list.GetClientHeight(); };

    grow(50);
    CHECK(list.GetScrollTop() == Catch::Approx(end()).margin(1.0f));
    CHECK_FALSE(list.IsPseudoClassSet("behind"));

    list.SetScrollTop(100.0f);
    settle();
    grow(80);
    CHECK(list.GetScrollTop() == 100.0f);
    CHECK(list.IsPseudoClassSet("behind"));

    rows.scroll_to(79);
    settle();
    CHECK(list.GetScrollTop() == Catch::Approx(end()).margin(1.0f));
    CHECK_FALSE(list.IsPseudoClassSet("behind"));
}
