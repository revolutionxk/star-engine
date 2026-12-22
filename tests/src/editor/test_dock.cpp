#include <RmlUi/Core/ElementDocument.h>

#include <catch2/catch_test_macros.hpp>

#include "helpers/ui_fixture.hpp"
#include "ui/dock.hpp"

using namespace star;
using editor::Region;

namespace test {
    class NotePanel final : public editor::Panel {
      public:
        NotePanel(std::string title, const Region home) : Panel(std::move(title), "box", home) {}

        [[nodiscard]] std::string view() const override {
            return "note";
        }

        void show_in(ui::Model& model) override {
            model.show("note", m_note);
        }

      private:
        ui::Value<std::string> m_note{"Hello"};
    };

    class DockFixture : public UiFixture {
      public:
        DockFixture() {
            const std::filesystem::path assets{STAR_TEST_ASSET_DIR};
            m_project.add_text("Assets/UI/panels/note.rml", "<p class=\"note\">{{note}}</p>");
            std::filesystem::copy(assets / "ui/editor/templates", m_project.root() / "Assets/UI/templates");
            ui.mount("editor", m_project.root() / "Assets/UI");
            ui.mount("icons", assets / "icons/lucide");
        }

        Rml::ElementDocument& attach(editor::Dock& dock) {
            std::string body = R"(<div data-model="dock">)";
            for (const std::string id : {"left", "center", "bottom", "right"})
                body += "<div id=\"" + id + "\" data-alias-region=\"" + id + "\"><template src=\"region\"/></div>";
            auto& document =
                show(body + "</div>", R"(<link type="text/template" href="/editor/templates/region.rml"/>)");
            dock.attach(document);
            step(dock);
            return document;
        }

        void step(editor::Dock& dock) {
            dock.update(0.0f);
            settle();
        }
    };
} // namespace test

TEST_CASE_METHOD(test::DockFixture, "A dock shows one panel of each region and keeps its tabs", "[editor][dock]") {
    editor::Dock dock{ui.game()};
    const auto& scene = dock.add<test::NotePanel>("Scene", Region::Center);
    const auto& game = dock.add<test::NotePanel>("Game", Region::Center);
    auto& document = attach(dock);

    CHECK(scene.is_visible());
    CHECK_FALSE(game.is_visible());
    CHECK(document.QuerySelector("#center .tab.active span")->GetInnerRML() == "Scene");
    CHECK(document.QuerySelector("#center .panel.shown .note")->GetInnerRML() == "Hello");

    dock.close(scene);
    step(dock);
    CHECK(game.is_visible());
    CHECK_FALSE(dock.is_open(scene));
    CHECK(document.QuerySelector("#center .tab.active span")->GetInnerRML() == "Game");
}

TEST_CASE_METHOD(test::DockFixture, "A moved panel is built again in its new region", "[editor][dock]") {
    editor::Dock dock{ui.game()};
    dock.add<test::NotePanel>("Scene", Region::Center);
    const auto& log = dock.add<test::NotePanel>("Log", Region::Bottom);
    auto& document = attach(dock);

    dock.move(log, Region::Center);
    step(dock);
    CHECK(log.is_visible());
    CHECK(document.QuerySelector("#bottom .panel") == nullptr);
    CHECK(document.QuerySelector("#center .panel.shown .note")->GetInnerRML() == "Hello");
}

TEST_CASE_METHOD(test::DockFixture, "A layout survives a restart", "[editor][dock]") {
    nlohmann::json layout;
    {
        editor::Dock dock{ui.game()};
        dock.add<test::NotePanel>("Scene", Region::Center);
        const auto& log = dock.add<test::NotePanel>("Log", Region::Bottom);
        const auto& notes = dock.add<test::NotePanel>("Notes", Region::Right);
        dock.move(log, Region::Right);
        dock.close(notes);
        layout = dock.layout();
    }
    layout["panels"]["Gone"] = {{"region", "left"}, {"open", true}};
    layout["panels"]["Scene"]["region"] = "nowhere";

    editor::Dock dock{ui.game()};
    const auto& scene = dock.add<test::NotePanel>("Scene", Region::Center);
    const auto& log = dock.add<test::NotePanel>("Log", Region::Bottom);
    const auto& notes = dock.add<test::NotePanel>("Notes", Region::Right);
    dock.restore(layout);
    CHECK(scene.is_visible());
    CHECK(log.is_visible());
    CHECK_FALSE(dock.is_open(notes));
    CHECK(dock.layout()["panels"]["Log"]["region"] == "right");

    dock.reset();
    CHECK(dock.is_open(notes));
    CHECK(dock.layout()["panels"]["Log"]["region"] == "bottom");
}
