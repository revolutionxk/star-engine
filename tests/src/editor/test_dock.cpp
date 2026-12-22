#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "helpers/approx.hpp"
#include "helpers/ui_fixture.hpp"
#include "ui/dock.hpp"
#include "ui/popups.hpp"

using namespace star;

namespace test {
    class NotePanel final : public editor::Panel {
      public:
        explicit NotePanel(std::string title, const bool is_scene = false)
            : Panel(std::move(title), "box"), m_is_scene(is_scene) {}

        [[nodiscard]] std::string view() const override {
            return "note";
        }

        [[nodiscard]] bool is_see_through() const override {
            return m_is_scene;
        }

        void show_in(ui::Model& model) override {
            model.show("note", m_note);
        }

        void place(const editor::Rect& pixels, const Vector2&) override {
            area = pixels;
        }

        editor::Rect area{};

      private:
        ui::Value<std::string> m_note{"Hello"};
        bool m_is_scene;
    };

    class DockFixture : public UiFixture {
      public:
        DockFixture() {
            m_project.add_text("Assets/UI/panels/note.rml", "<p class=\"note\">{{note}}</p>");
            ui.mount("editor", m_project.root() / "Assets/UI");
            ui.mount("icons", std::filesystem::path{STAR_TEST_ASSET_DIR} / "icons/lucide");
            m_canvas.context().ActivateTheme("still", true);
            m_dock.restore({{"tree",
                             {{"row",
                               {{{"tabs", {"Tree"}}, {"size", 200.0f}},
                                {{"tabs", {"Scene"}}},
                                {{"tabs", {"Files", "Log"}}, {"size", 250.0f}}}}}}});
        }

        Rml::ElementDocument& attach() {
            m_project.add_text("Assets/UI/panel.rml",
                               "<rml><head><style>body { pointer-events: none; }</style></head><body/></rml>");
            std::string layers;
            for (const std::string id : {"frames", "rims", "dividers", "drop-mark", "tabs"})
                layers += "<div id=\"" + id + "\"/>";
            m_document = &show_on(m_canvas, "<div id=\"workspace\"/><div id=\"no-panels\"/>" + layers,
                                  "<style>div { position: absolute; left: 0; top: 0; }"
                                  "#workspace { width: 800px; height: 600px; }"
                                  ".tab, .handle, .divider { drag: drag; pointer-events: auto; }"
                                  ".handle { width: 100%; height: 34px; }"
                                  ".grip { display: none; } .label { pointer-events: none; }</style>");
            m_dock.attach(*m_document, *m_document);
            step(3);
            return *m_document;
        }

        void step(const int count = 1) {
            for (int i = 0; i < count; ++i) {
                ui.update();
                m_dock.update(0.016f);
            }
            ui.update();
        }

        void carry(const Vector2& from, const Vector2& to) {
            hold(from, to);
            mouse_button(SDL_EVENT_MOUSE_BUTTON_UP);
            step(2);
        }

        void hold(const Vector2& from, const Vector2& to) {
            move(from.x, from.y);
            mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN);
            for (const f32 way : {0.25f, 0.5f, 1.0f}) {
                const auto at = from + (to - from) * way;
                move(at.x, at.y);
                step();
            }
        }

        [[nodiscard]] Vector2 tab(const std::string& title) const {
            for (auto* label : labels())
                if (label->GetInnerRML() == title) {
                    auto& tab = *label->GetParentNode();
                    return ui::origin_of(tab) + ui::size_of(tab) * 0.5f;
                }
            FAIL("There is no tab " << title);
            return {};
        }

        [[nodiscard]] Rml::ElementList labels() const {
            Rml::ElementList labels;
            m_document->QuerySelectorAll(labels, ".tab .label");
            return labels;
        }

        ui::Canvas& m_canvas{ui.create_canvas("editor")};
        editor::Popups m_popups{m_canvas};
        editor::Dock m_dock{ui, m_canvas, m_popups};
        NotePanel& tree{m_dock.add<NotePanel>("Tree")};
        NotePanel& scene{m_dock.add<NotePanel>("Scene", true)};
        NotePanel& files{m_dock.add<NotePanel>("Files")};
        NotePanel& log{m_dock.add<NotePanel>("Log")};
        Rml::ElementDocument* m_document{nullptr};
    };
} // namespace test

TEST_CASE_METHOD(test::DockFixture, "A dock shows the active panel of each pane", "[editor][dock]") {
    attach();
    CHECK(scene.is_visible());
    CHECK(files.is_visible());
    CHECK_FALSE(log.is_visible());
    CHECK(tree.area.size.x == test::approx(200.0f));
    CHECK(scene.area.position.y == test::approx(34.0f));
    CHECK(m_canvas.context().GetRootElement()->QuerySelector(".shown .note")->GetInnerRML() == "Hello");

    const auto place = tab("Log");
    click(place.x, place.y);
    step();
    CHECK(log.is_visible());
    CHECK_FALSE(files.is_visible());
}

TEST_CASE_METHOD(test::DockFixture, "A tab dragged over a side splits that pane", "[editor][dock]") {
    attach();
    const auto target = scene.area;
    hold(tab("Log"), {target.position.x + target.size.x * 0.5f, target.bottom() - 40.0f});
    CHECK(m_dock.is_dragging());
    CHECK(m_document->GetElementById("drop-mark")->IsClassSet("shown"));
    CHECK(scene.area == target);

    mouse_button(SDL_EVENT_MOUSE_BUTTON_UP);
    step(2);
    CHECK_FALSE(m_dock.is_dragging());
    CHECK(log.is_visible());
    CHECK(log.area.position.x == test::approx(target.position.x));
    CHECK(log.area.position.y > scene.area.bottom());
    CHECK(log.area.size.x == test::approx(target.size.x));
    CHECK(files.is_visible());
}

TEST_CASE_METHOD(test::DockFixture, "Tabs make way for the tab that is dragged between them", "[editor][dock]") {
    attach();
    const auto log_place = tab("Log");
    const auto files_place = tab("Files");
    hold(files_place, {log_place.x + 40.0f, log_place.y});
    CHECK(tab("Log").x < log_place.x);
    mouse_button(SDL_EVENT_MOUSE_BUTTON_UP);
    step(2);
    CHECK(tab("Log").x < tab("Files").x);

    carry(tab("Tree"), {tab("Log").x - 10.0f, tab("Log").y});
    CHECK(tab("Tree").x < tab("Log").x);
    CHECK(scene.area.position.x == test::approx(0.0f));
}

TEST_CASE_METHOD(test::DockFixture, "Giving up a drag changes nothing", "[editor][dock]") {
    attach();
    const auto before = m_dock.layout();
    hold(tab("Tree"), {500.0f, 300.0f});
    m_dock.cancel_drag();
    mouse_button(SDL_EVENT_MOUSE_BUTTON_UP);
    step(2);
    CHECK(m_dock.layout() == before);

    carry(tab("Tree"), {tab("Tree").x + 3.0f, tab("Tree").y});
    CHECK(m_dock.layout() == before);

    carry(tab("Tree"), {-300.0f, -300.0f});
    CHECK(m_dock.layout() == before);
}

TEST_CASE_METHOD(test::DockFixture, "The empty part of a tab bar carries the whole pane", "[editor][dock]") {
    attach();
    carry({780.0f, 15.0f}, {5.0f, 300.0f});
    CHECK(files.area.position.x == test::approx(0.0f));
    CHECK(tab("Log").x < tree.area.position.x);
}

TEST_CASE_METHOD(test::DockFixture, "A divider resizes the panes around it", "[editor][dock]") {
    attach();
    carry({203.0f, 300.0f}, {263.0f, 300.0f});
    CHECK(tree.area.size.x == test::approx(260.0f));
    CHECK(files.area.size.x == test::approx(250.0f));
}

TEST_CASE_METHOD(test::DockFixture, "A maximized panel covers the others until it is restored", "[editor][dock]") {
    attach();
    m_dock.toggle_maximized(files);
    step(2);
    CHECK(files.area.size.x == test::approx(800.0f));
    CHECK_FALSE(scene.is_visible());
    m_dock.show(tree);
    step(2);
    CHECK(scene.is_visible());
    CHECK(files.area.size.x == test::approx(250.0f));
}

TEST_CASE_METHOD(test::DockFixture, "A closed panel comes back to its place, even after a restart", "[editor][dock]") {
    attach();
    const auto place = tree.area;
    m_dock.close(tree);
    step(2);
    CHECK_FALSE(m_dock.is_open(tree));
    CHECK_FALSE(tree.is_visible());
    CHECK(scene.area.position.x == test::approx(0.0f));

    const auto saved = m_dock.layout();
    m_dock.restore(saved);
    CHECK_FALSE(m_dock.is_open(tree));
    m_dock.show(tree);
    step(2);
    CHECK(tree.area == place);
}

TEST_CASE_METHOD(test::DockFixture, "A layout that makes no sense gives the usual one", "[editor][dock]") {
    m_dock.restore({{"sizes", {{"left", 3}}}, {"panels", "none"}});
    CHECK(m_dock.is_open(scene));
    m_dock.restore(nullptr);
    CHECK(m_dock.is_open(scene));
}
