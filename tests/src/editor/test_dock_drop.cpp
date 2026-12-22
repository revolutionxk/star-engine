#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/dock_drop.hpp"
#include "helpers/approx.hpp"

using namespace star;
using editor::DockDrop;
using editor::DockTree;
using editor::Rect;
using editor::Side;

static constexpr Rect SCREEN{{10.0f, 40.0f}, {1000.0f, 600.0f}};

static DockTree usual() {
    DockTree tree{[](const std::string& tab) { return tab == "Scene"; }};
    REQUIRE(tree.load({{"row",
                        {{{"tabs", {"Tree"}}, {"size", 200.0f}},
                         {{"column", {{{"tabs", {"Scene"}}}, {{"tabs", {"Files", "Log"}}, {"size", 150.0f}}}}},
                         {{"tabs", {"Details"}}, {"size", 250.0f}}}}},
                      [](const std::string&) { return true; }));
    tree.arrange(SCREEN);
    return tree;
}

static Vector2 inside(const DockTree& tree, const std::string& tab, const f32 u, const f32 v) {
    const auto area = tree.find(tab)->content();
    return {area.position.x + area.size.x * u, area.position.y + area.size.y * v};
}

TEST_CASE("The middle of a pane adds a tab and its sides split it", "[editor][dock]") {
    const auto tree = usual();
    const auto side = [&tree](const f32 u, const f32 v) { return drop_at(tree, inside(tree, "Scene", u, v))->side; };
    CHECK_FALSE(side(0.5f, 0.5f));
    CHECK(side(0.1f, 0.4f) == Side::Left);
    CHECK(side(0.9f, 0.6f) == Side::Right);
    CHECK(side(0.4f, 0.1f) == Side::Top);
    CHECK(side(0.6f, 0.9f) == Side::Bottom);
    CHECK(drop_at(tree, inside(tree, "Scene", 0.5f, 0.5f))->leaf == tree.find("Scene")->id);
}

TEST_CASE("A pane too small to split only takes tabs", "[editor][dock]") {
    const auto tree = usual();
    CHECK_FALSE(drop_at(tree, inside(tree, "Tree", 0.2f, 0.5f))->side);
    CHECK(drop_at(tree, inside(tree, "Tree", 0.5f, 0.9f))->side == Side::Bottom);
}

TEST_CASE("The edges of the window dock along the whole window", "[editor][dock]") {
    const auto tree = usual();
    CHECK(*drop_at(tree, {12.0f, 300.0f}) == DockDrop{.side = Side::Left});
    CHECK(*drop_at(tree, {1005.0f, 300.0f}) == DockDrop{.side = Side::Right});
    CHECK(*drop_at(tree, {500.0f, 20.0f}) == DockDrop{.side = Side::Top});
    CHECK(*drop_at(tree, {500.0f, 638.0f}) == DockDrop{.side = Side::Bottom});
}

TEST_CASE("The preview is exactly where the pane lands", "[editor][dock]") {
    const std::vector<std::string> tabs{"Details"};
    for (const auto& place : {DockDrop{.leaf = usual().find("Scene")->id, .side = Side::Right},
                              DockDrop{.leaf = usual().find("Scene")->id, .side = Side::Bottom},
                              DockDrop{.leaf = usual().find("Tree")->id, .side = Side::Top},
                              DockDrop{.side = Side::Left}, DockDrop{.side = Side::Bottom}}) {
        auto tree = usual();
        const auto size = tree.find("Details")->rect.size;
        const auto preview = landing_of(tree, place, tabs, size);
        drop(tree, place, tabs, size);
        CHECK(tree.find("Details")->rect == preview);
        CHECK(tree.find("Details")->tabs == tabs);
        const auto& root = tree.root().rect;
        CHECK(preview.right() <= root.right() + 0.1f);
        CHECK(preview.bottom() <= root.bottom() + 0.1f);
    }
}

TEST_CASE("A pane keeps its width when it moves beside the scene", "[editor][dock]") {
    auto tree = usual();
    drop(tree, {.leaf = tree.find("Scene")->id, .side = Side::Left}, {"Details"}, tree.find("Details")->rect.size);
    CHECK(tree.find("Details")->rect.size.x == test::approx(250.0f));
    CHECK(tree.find("Tree")->rect.size.x == test::approx(200.0f));
}

TEST_CASE("Tabs move together, in order, and keep the active one", "[editor][dock]") {
    auto tree = usual();
    tree.find("Files")->active = "Log";
    drop(tree, {.leaf = tree.find("Tree")->id, .index = 0}, {"Files", "Log"}, {});
    CHECK(tree.find("Tree")->tabs == std::vector<std::string>{"Files", "Log", "Tree"});
    CHECK(tree.find("Tree")->active == "Log");
}

TEST_CASE("Dropping everything back on its own pane changes nothing", "[editor][dock]") {
    auto tree = usual();
    const auto before = tree.save();
    drop(tree, {.leaf = tree.find("Files")->id, .side = Side::Left}, {"Files", "Log"}, {});
    CHECK(tree.save() == before);

    drop(tree, {.leaf = tree.find("Files")->id, .index = 1}, {"Files"}, {});
    CHECK(tree.find("Files")->tabs == std::vector<std::string>{"Log", "Files"});
}
