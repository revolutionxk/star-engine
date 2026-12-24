#include <array>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/color.hpp"
#include "helpers/ui_fixture.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "ui/color_picker.hpp"
#include "ui/popups.hpp"
#include "ui/properties.hpp"

using namespace star;

namespace test {
    struct PropertyElements {
        editor::PropertyInstancer m_instancer;
    };

    class PropertyFixture : protected PropertyElements, public UiFixture {
      public:
        PropertyFixture() {
            ui.mount("icons", std::filesystem::path{STAR_TEST_ASSET_DIR} / "icons/lucide");
            Rml::Factory::RegisterElementInstancer("property", &m_instancer);
        }

        Rml::ElementDocument& open() {
            auto& model = ui.game().create_model("sheet");
            m_sheet.show_in(model);
            m_sheet.publish();
            auto& document = show(
                R"rml(<div data-model="sheet"><div class="section" data-for="section, s : sections" data-attr-name="section.title")rml"
                R"rml( data-class-switched="section.has_toggle" data-if="section.is_shown">)rml"
                R"rml(<div class="row" data-for="row, r : section.rows" data-attr-name="row.label" data-if="row.is_shown")rml"
                R"rml( data-class-off="!row.is_enabled" data-class-changed="row.is_changed">)rml"
                R"rml(<property data-attr-key="row.key"/><p class="reset" data-event-click="reset(s, r)">x</p></div></div></div>)rml");
            m_popups.attach(document);
            settle();
            return document;
        }

        editor::Popups m_popups{ui.game()};
        editor::ColorPicker m_colors{ui.game(), m_popups};
        editor::PropertySheet m_sheet{{m_instancer, m_popups, m_colors}};
    };
} // namespace test

TEST_CASE_METHOD(test::PropertyFixture, "A reflected type becomes a list of fields that edit it",
                 "[editor][properties]") {
    rendering::PostProcessSettings settings;
    int commits = 0;
    auto& types = reflection::TypeRegistry::instance();
    types.register_type<rendering::PostProcessSettings>();
    m_sheet.add_section("Post processing", "image", "g")
        .properties.add_fields(*types.find<rendering::PostProcessSettings>(), [&settings] { return &settings; },
                               {.begin = [] {}, .commit = [&commits] { ++commits; }});
    auto& document = open();

    auto* exposure = document.QuerySelector(R"(.row[name="Exposure"] number)");
    REQUIRE(exposure);
    CHECK(exposure->GetAttribute("value", 0.0f) == settings.exposure);
    settings.exposure = 2.0f;
    settle();
    CHECK(exposure->GetAttribute("value", 0.0f) == 2.0f);

    auto* bloom = document.QuerySelector(R"(.row[name="Bloom"] switch)");
    REQUIRE(bloom);
    const bool was_on = bloom->HasAttribute("checked");
    bloom->Click();
    CHECK(commits == 1);
    m_sheet.refresh();
    settle();
    CHECK(bloom->HasAttribute("checked") != was_on);
    CHECK(document.QuerySelector(R"(.row[name="Threshold"])")->IsClassSet("off") == was_on);
}

TEST_CASE_METHOD(test::PropertyFixture,
                 "Groups become sections with a switch when everything hangs from the first field",
                 "[editor][properties]") {
    rendering::PostProcessSettings settings;
    settings.bloom_threshold = 3.0f;
    auto& types = reflection::TypeRegistry::instance();
    types.register_type<rendering::PostProcessSettings>();
    m_sheet.add_groups(
        *types.find<rendering::PostProcessSettings>(), [&settings] { return &settings; }, editor::Edit::untracked());
    auto& document = open();
    Rml::ElementList sections;
    document.QuerySelectorAll(sections, ".section");
    const auto section = [&](const std::string& title) {
        return *std::ranges::find(sections, title,
                                  [](auto* e) { return e->template GetAttribute<Rml::String>("name", {}); });
    };
    CHECK(section("Bloom")->IsClassSet("switched"));
    CHECK_FALSE(section("Edges")->IsClassSet("switched"));
    CHECK(document.QuerySelector(R"(.row[name="Bloom"])") == nullptr);

    auto* threshold = document.QuerySelector(R"(.row[name="Threshold"])");
    REQUIRE(threshold);
    CHECK(threshold->IsClassSet("changed"));
    threshold->QuerySelector(".reset")->Click();
    CHECK(settings.bloom_threshold == rendering::PostProcessSettings{}.bloom_threshold);
    m_sheet.refresh();
    settle();
    CHECK_FALSE(threshold->IsClassSet("changed"));

    m_sheet.search("thresh");
    m_sheet.refresh();
    settle();
    CHECK(threshold->IsVisible());
    CHECK_FALSE(section("Edges")->IsVisible());
}

TEST_CASE_METHOD(test::PropertyFixture, "A field of several things shows when they differ, and changes them all",
                 "[editor][properties]") {
    std::array<rendering::PostProcessSettings, 2> settings;
    settings[1].exposure = 3.0f;
    auto& types = reflection::TypeRegistry::instance();
    types.register_type<rendering::PostProcessSettings>();
    const editor::PropertyData data{
        {[&settings]() -> void* { return &settings[0]; }, [&settings]() -> void* { return &settings[1]; }}};
    m_sheet.add_section("Post processing", "image", "g")
        .properties.add_fields(*types.find<rendering::PostProcessSettings>(), data, editor::Edit::untracked());
    auto& document = open();

    auto* exposure = document.QuerySelector(R"(.row[name="Exposure"] number)");
    REQUIRE(exposure);
    CHECK(exposure->HasAttribute("mixed"));
    CHECK_FALSE(document.QuerySelector(R"(.row[name="Threshold"] number)")->HasAttribute("mixed"));

    exposure->Click();
    settle();
    type("2");
    press(SDLK_RETURN);
    settle();
    CHECK(settings[0].exposure == 2.0f);
    CHECK(settings[1].exposure == 2.0f);
    CHECK_FALSE(exposure->HasAttribute("mixed"));
}

TEST_CASE_METHOD(test::PropertyFixture, "A typed number is one edit from its beginning to its commit",
                 "[editor][properties]") {
    f32 value = 1.0f;
    std::vector<std::string> steps;
    m_sheet.add_section("Numbers", "box", "k")
        .properties.add_number(
            "One",
            {.get = [&value] { return value; },
             .set =
                 [&](const f32& changed) {
                     value = changed;
                     steps.emplace_back("set");
                 }},
            {},
            {.begin = [&steps] { steps.emplace_back("begin"); }, .commit = [&steps] { steps.emplace_back("commit"); }});
    auto* number = open().QuerySelector("number");
    REQUIRE(number);
    number->Click();
    settle();
    type("7");
    press(SDLK_RETURN);
    settle();
    CHECK(value == 7.0f);
    CHECK(steps == std::vector<std::string>{"begin", "set", "commit"});
}

TEST_CASE_METHOD(test::PropertyFixture, "Fields of a cleared sheet stop reading their data", "[editor][properties]") {
    int reads = 0;
    m_sheet.add_section("Numbers", "box", "k")
        .properties.add_number("One", {.get = [&reads] { return static_cast<f32>(++reads); }, .set = [](const f32&) {}},
                               {}, editor::Edit::untracked());
    open();
    CHECK(reads > 0);
    m_sheet.clear();
    const int before = reads;
    settle();
    CHECK(reads == before);
}

TEST_CASE_METHOD(test::PropertyFixture, "The menu for systems without their own runs the chosen action",
                 "[editor][popups]") {
    auto& document = open();
    int chosen = 0;
    bool closed = false;
    m_popups.open_menu({10.0f, 10.0f},
                       {{.label = "First", .action = [&chosen] { chosen = 1; }},
                        {},
                        {.label = "Off", .action = [&chosen] { chosen = 2; }, .enabled = false},
                        {.label = "Second", .action = [&chosen] { chosen = 3; }}},
                       [&closed] { closed = true; });
    REQUIRE(m_popups.is_open());
    Rml::ElementList entries;
    document.QuerySelectorAll(entries, ".entry");
    REQUIRE(entries.size() == 3);
    CHECK(entries[1]->IsClassSet("off"));

    entries[2]->Click();
    CHECK(chosen == 3);
    CHECK(closed);
    CHECK_FALSE(m_popups.is_open());
    m_popups.update();
    CHECK(document.QuerySelector(".entry") == nullptr);
}

TEST_CASE("A color survives the trip through hue, saturation and value", "[editor][color]") {
    for (const Vector3 color : {Vector3{0.2f, 0.4f, 0.9f}, Vector3{1.0f, 0.0f, 0.3f}, Vector3{0.5f, 0.5f, 0.5f}}) {
        const auto back = editor::rgb_of(editor::hsv_of(color));
        CHECK(back.x == Catch::Approx(color.x).margin(1e-4));
        CHECK(back.y == Catch::Approx(color.y).margin(1e-4));
        CHECK(back.z == Catch::Approx(color.z).margin(1e-4));
    }
    CHECK(editor::color_of_temperature(2000.0f).z < 0.3f);
    CHECK(editor::color_of_temperature(12000.0f).x < 0.9f);
}
