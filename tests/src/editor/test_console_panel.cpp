#include <catch2/catch_test_macros.hpp>

#include "helpers/ui_fixture.hpp"
#include "panels/console_panel.hpp"
#include "ui/popups.hpp"

using namespace star;

namespace test {
    class ConsoleFixture : public UiFixture {
      protected:
        ConsoleFixture() {
            m_console.show_in(ui.game().create_model("console"));
            m_console.set_visible(true);
            m_list =
                show(R"rml(<div data-model="console"><rows id="box" row="20" style="width: 400px; height: 400px;")rml"
                     R"rml( data-attr-count="rows_count" data-event-range="rows_scrolled(ev.first, ev.visible)">)rml"
                     R"rml(<p data-for="row : rows">{{row.from}}: {{row.text}} x{{row.times}}</p></rows></div>)rml")
                    .GetElementById("box");
        }

        [[nodiscard]] std::vector<std::string> lines() {
            m_console.update(0.0f);
            settle();
            Rml::ElementList found;
            m_list->QuerySelectorAll(found, "p");
            std::vector<std::string> lines;
            for (auto* line : found)
                if (line->IsVisible())
                    lines.push_back(line->GetInnerRML());
            return lines;
        }

        editor::Popups m_popups{ui.game()};
        editor::ConsolePanel m_console{m_popups};
        Rml::Element* m_list{nullptr};
    };
} // namespace test

TEST_CASE_METHOD(test::ConsoleFixture, "The console counts a message that repeats instead of listing it again",
                 "[editor][console]") {
    static_cast<void>(lines());
    STAR_LOG_INFO(LogCategory::Physics, "Body woke up");
    STAR_LOG_INFO(LogCategory::Physics, "Body woke up");
    STAR_LOG_INFO(LogCategory::Game, "Body woke up");
    STAR_LOG_INFO(LogCategory::Physics, "Body woke up");

    const auto shown = lines();
    REQUIRE(shown.size() >= 3);
    CHECK(shown[shown.size() - 3] == "Physics: Body woke up x2");
    CHECK(shown[shown.size() - 2] == "Game: Body woke up x1");
    CHECK(shown.back() == "Physics: Body woke up x1");
}

TEST_CASE_METHOD(test::ConsoleFixture, "The console tells about errors until it is opened", "[editor][console]") {
    m_console.set_visible(false);
    STAR_LOG_WARN(LogCategory::Game, "Almost");
    STAR_LOG_ERROR(LogCategory::Game, "Broken");
    STAR_LOG_ERROR(LogCategory::Game, "Broken");
    m_console.update(0.0f);
    CHECK(m_console.alerts() == 2);

    m_console.set_visible(true);
    m_console.update(0.0f);
    CHECK(m_console.alerts() == 0);
}
