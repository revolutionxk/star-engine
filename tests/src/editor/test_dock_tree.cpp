#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/dock_tree.hpp"
#include "helpers/approx.hpp"

using namespace star;
using editor::DockTree;
using editor::Rect;
using editor::Side;

static constexpr Rect SCREEN{{0.0f, 0.0f}, {1000.0f, 600.0f}};
static constexpr f32 GAP = DockTree::GAP;

static DockTree tree_of(const nlohmann::json& layout) {
    DockTree tree{[](const std::string& tab) { return tab == "Scene"; }};
    REQUIRE(tree.load(layout, [](const std::string& tab) { return tab != "Gone"; }));
    tree.arrange(SCREEN);
    return tree;
}

static nlohmann::json tabs(const std::vector<std::string>& names, const f32 size = 0.0f) {
    return {{"tabs", names}, {"size", size}};
}

static nlohmann::json usual() {
    return {{"row",
             {tabs({"Tree"}, 200.0f),
              {{"column", {tabs({"Scene", "Game"}), tabs({"Files", "Log"}, 150.0f)}}},
              tabs({"Details"}, 250.0f)}}};
}

static Rect rect_of(const DockTree& tree, const std::string& tab) {
    const auto* leaf = tree.find(tab);
    REQUIRE(leaf);
    return leaf->rect;
}

TEST_CASE("The flexible pane takes the room that the others leave", "[editor][dock]") {
    auto tree = tree_of(usual());
    CHECK(rect_of(tree, "Tree") == Rect{{0.0f, 0.0f}, {200.0f, 600.0f}});
    CHECK(rect_of(tree, "Scene").size.x == test::approx(1000.0f - 200.0f - 250.0f - 2.0f * GAP));
    CHECK(rect_of(tree, "Scene").size.y == test::approx(600.0f - 150.0f - GAP));

    tree.arrange({{}, {1400.0f, 900.0f}});
    CHECK(rect_of(tree, "Tree").size.x == 200.0f);
    CHECK(rect_of(tree, "Details").size.x == 250.0f);
    CHECK(rect_of(tree, "Files").size.y == 150.0f);
}

TEST_CASE("Panes shrink to fit a small window and come back when it grows", "[editor][dock]") {
    auto tree = tree_of(usual());
    tree.arrange({{}, {460.0f, 300.0f}});
    const auto details = rect_of(tree, "Details");
    CHECK(details.position.x + details.size.x == test::approx(460.0f, 0.01f));
    CHECK(details.size.x < 250.0f);

    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "Details").size.x == 250.0f);
}

TEST_CASE("A split takes its room only from the pane that was split", "[editor][dock]") {
    auto tree = tree_of(usual());
    const auto scene = rect_of(tree, "Scene");
    tree.remove("Log");
    tree.split(*tree.find("Scene"), Side::Right, {"Log"}, 180.0f);
    tree.arrange(SCREEN);

    CHECK(rect_of(tree, "Log").size.x == 180.0f);
    CHECK(rect_of(tree, "Log").position.x + 180.0f == test::approx(scene.position.x + scene.size.x));
    CHECK(rect_of(tree, "Scene").size.x == test::approx(scene.size.x - 180.0f - GAP));
    CHECK(rect_of(tree, "Tree").size.x == 200.0f);
    CHECK(rect_of(tree, "Files").size.x == test::approx(scene.size.x));
}

TEST_CASE("Splitting beside a pane of the same row does not nest", "[editor][dock]") {
    auto tree = tree_of(usual());
    tree.split(*tree.find("Tree"), Side::Right, {"New"}, 90.0f);
    CHECK(tree.root().children.size() == 4);
    CHECK(tree.root().children[1]->tabs.front() == "New");
}

TEST_CASE("Docking to an edge of the whole window spans it", "[editor][dock]") {
    auto tree = tree_of(usual());
    tree.split(tree.root(), Side::Bottom, {"New"}, 120.0f);
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "New") == Rect{{0.0f, 480.0f}, {1000.0f, 120.0f}});
    CHECK(rect_of(tree, "Tree").size.y == test::approx(480.0f - GAP));
}

TEST_CASE("An empty pane goes away and its split collapses", "[editor][dock]") {
    auto tree = tree_of(usual());
    tree.remove("Files");
    CHECK(tree.find("Log")->active == "Log");
    tree.remove("Log");
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "Scene").size.y == 600.0f);
    CHECK(tree.root().children.size() == 3);

    for (const auto* tab : {"Tree", "Scene", "Game", "Details"})
        tree.remove(tab);
    CHECK(tree.is_empty());
    tree.insert(tree.root(), "Scene", 0);
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "Scene") == SCREEN);
}

TEST_CASE("A collapsed split joins the split around it", "[editor][dock]") {
    auto tree = tree_of({{"row",
                          {tabs({"A"}, 300.0f),
                           {{"column", {{{"row", {tabs({"B"}, 100.0f), tabs({"C"}, 100.0f)}}}, tabs({"D"}, 100.0f)}},
                            {"size", 700.0f}}}}});
    tree.remove("D");
    CHECK(tree.root().children.size() == 3);
}

TEST_CASE("A divider pushes the panes that it reaches", "[editor][dock]") {
    auto tree = tree_of({{"row", {tabs({"A"}, 300.0f), tabs({"B"}, 200.0f), tabs({"C"}, 486.0f)}}});
    auto& row = tree.root();
    const auto sizes = DockTree::sizes_of(row);
    DockTree::move_divider(row, 0, sizes, 250.0f);
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "A").size.x == test::approx(550.0f));
    CHECK(rect_of(tree, "B").size.x == test::approx(DockTree::MIN_SIZE.x));
    CHECK(rect_of(tree, "C").size.x < 486.0f);

    DockTree::move_divider(row, 0, sizes, 0.0f);
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "B").size.x == test::approx(200.0f));

    DockTree::equalize(row);
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "A").size.x == test::approx(rect_of(tree, "C").size.x));
}

TEST_CASE("A closed tab remembers where it was", "[editor][dock]") {
    auto tree = tree_of(usual());

    const auto log = tree.spot_of("Log");
    tree.remove("Log");
    tree.put_back("Log", log);
    CHECK(tree.find("Log") == tree.find("Files"));

    const auto before = rect_of(tree, "Tree");
    const auto spot = tree.spot_of("Tree");
    tree.remove("Tree");
    tree.arrange(SCREEN);
    tree.put_back("Tree", spot);
    tree.arrange(SCREEN);
    CHECK(rect_of(tree, "Tree") == before);

    const auto details = tree.spot_of("Details");
    tree.remove("Details");
    tree.remove("Scene");
    tree.put_back("Details", details);
    CHECK(tree.root().children.back()->tabs.front() == "Details");
}

TEST_CASE("A layout is saved and loaded, without what no longer exists", "[editor][dock]") {
    auto tree = tree_of(usual());
    tree.find("Scene")->active = "Game";
    const auto saved = tree.save();
    CHECK(tree_of(saved).save() == saved);
    CHECK(tree_of(saved).find("Scene")->active == "Game");

    const auto partial =
        tree_of({{"row", {tabs({"Gone"}, 200.0f), tabs({"Scene", "Scene"}), {{"column", nlohmann::json::array()}}}}});
    CHECK(partial.root().tabs == std::vector<std::string>{"Scene"});

    DockTree broken{[](const std::string&) { return false; }};
    CHECK_FALSE(broken.load({{"sizes", 3}}, [](const std::string&) { return true; }));
    CHECK_FALSE(broken.load(nlohmann::json::array(), [](const std::string&) { return true; }));
}

TEST_CASE("A copy of a tree can be changed on its own", "[editor][dock]") {
    const auto tree = tree_of(usual());
    auto copy = tree.copy();
    copy.remove("Tree");
    CHECK(copy.find("Tree") == nullptr);
    CHECK(tree.find("Tree") != nullptr);
    CHECK(copy.find("Scene")->id == tree.find("Scene")->id);
}
