#include "hierarchy_panel.hpp"

#include <algorithm>
#include <cctype>

#include "../core/commands/entity_commands.hpp"
#include "../core/entity_presets.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr int RIGHT_BUTTON = 1;

    static bool contains_ignoring_case(const std::string_view text, const std::string_view part) {
        return !std::ranges::search(text, part, [](const unsigned char a, const unsigned char b) {
                    return std::tolower(a) == std::tolower(b);
                }).empty();
    }

    void HierarchyPanel::show_in(ui::Model& model) {
        model.show("search", m_search);
        model.show("hint", m_hint);
        model.show("over", m_over);
        m_rows.show_in(model, "rows");

        model.on("create", [this](Rml::Event& event) {
            auto& button = *event.GetCurrentElement();
            const auto origin = ui::origin_of(button);
            open_menu({origin.x, origin.y + ui::size_of(button).y}, {});
        });
        model.on("toggle", [this](Rml::Event& event, const u64 id) {
            event.StopPropagation();
            toggle(id);
        });
        model.on("press", [this](Rml::Event& event, const u64 id, const int button) {
            m_editor.selection().select(entity_of(id));
            if (button == RIGHT_BUTTON)
                open_menu(ui::mouse_of(event), entity_of(id));
        });
        model.on("press_empty", [this](Rml::Event& event, const int button) {
            if (event.GetTargetElement() != event.GetCurrentElement())
                return;
            if (button == RIGHT_BUTTON)
                open_menu(ui::mouse_of(event), {});
            else
                m_editor.selection().clear();
        });
        model.on("hover", [this](const u64 id) { m_over = id; });
        model.on("drop", [this](Rml::Event& event, const u64 target) {
            event.StopPropagation();
            m_over = 0;
            if (const auto entity = ui::dragged(event, "entity"); !entity.empty())
                reparent(std::stoull(entity), target);
        });
    }

    void HierarchyPanel::toggle(const u64 id) {
        if (entity_of(id).has_children() && !m_expanded.erase(id))
            m_expanded.insert(id);
    }

    void HierarchyPanel::collect(const ecs::Entity& parent, const u32 depth, std::vector<Row>& rows) const {
        const auto selected = m_editor.selection().entity();
        const bool is_searching = !m_search->empty();
        for (const auto& entity : parent.children()) {
            const std::string name{entity.name()};
            const bool has_children = entity.has_children();
            const bool is_expanded = !is_searching && m_expanded.contains(entity.id());
            const auto visual = visual_of(entity);
            if (!is_searching || contains_ignoring_case(name, *m_search))
                rows.push_back({.id = entity.id(),
                                .name = name.empty() ? "Unnamed" : name,
                                .icon = std::string{"/icons/"} + visual.icon + ".svg",
                                .color = visual.star_class,
                                .depth = is_searching ? 0 : depth,
                                .has_children = has_children && !is_searching,
                                .is_expanded = is_expanded,
                                .is_selected = entity == selected});
            if (has_children && (is_expanded || is_searching))
                collect(entity, depth + 1, rows);
        }
    }

    void HierarchyPanel::update(const f32) {
        const auto selected = m_editor.selection().entity();
        const bool is_new = selected.is_valid() && selected.id() != m_last_selected;
        m_last_selected = selected.is_valid() ? selected.id() : 0;
        if (is_new)
            for (auto parent = selected.parent(); parent.is_valid(); parent = parent.parent())
                m_expanded.insert(parent.id());
        if (!is_visible())
            return;

        std::vector<Row> rows;
        collect(m_editor.scene().root(), 0, rows);
        m_hint = !rows.empty()       ? ""
                 : m_search->empty() ? "This scene is empty. Use + to create the first entity."
                                     : "No entity has this name.";
        m_rows.set(std::move(rows));
        if (is_new)
            if (const auto it = std::ranges::find(m_rows.all(), selected.id(), &Row::id); it != m_rows.all().end())
                m_rows.scroll_to(static_cast<int>(it - m_rows.all().begin()));
    }

    ecs::Entity HierarchyPanel::entity_of(const u64 id) const {
        return m_editor.scene().world().entity(id);
    }

    void HierarchyPanel::reparent(const u64 child, const u64 parent) {
        const auto entity = entity_of(child);
        const auto target = parent != 0 ? entity_of(parent) : m_editor.scene().root();
        if (!entity.is_valid() || entity.parent() == target)
            return;
        for (auto above = target; above.is_valid(); above = above.parent())
            if (above == entity)
                return;
        m_editor.commands().push(
            std::make_unique<ReparentCommand>(entity, target, "Move " + std::string{entity.name()}));
        if (parent != 0)
            m_expanded.insert(parent);
    }

    void HierarchyPanel::open_menu(const Vector2& at, const ecs::Entity& entity) {
        const auto parent = entity.is_valid() ? entity : m_editor.scene().root();
        const auto create = [this, parent](const char* name, std::vector<SavedComponent> components) {
            auto command = std::make_unique<CreateEntityCommand>(m_editor.scene().world(), name, parent,
                                                                 std::string{"Create "} + name, std::move(components));
            const auto* created = command.get();
            m_editor.commands().push(std::move(command));
            m_editor.selection().select(created->created());
        };

        std::vector<MenuItem> items{
            {.label = "Entity",
             .action = [create] { create("Entity", empty_entity_components()); },
             .icon = "circle-dashed"},
            {.label = "Camera",
             .action = [this, create] { create("Camera", camera_components(m_editor.scene().world())); },
             .icon = "camera"},
            {.label = "Light", .action = [create] { create("Light", point_light_components()); }, .icon = "lightbulb"},
            {.label = "Sky and sun", .action = [create] { create("Sky", sky_components()); }, .icon = "sun"},
            {.label = "Cube",
             .action = [this, create] { create("Cube", mesh_components(m_editor.resources(), Shape::Cube)); },
             .icon = "box"},
            {.label = "Sphere",
             .action = [this, create] { create("Sphere", mesh_components(m_editor.resources(), Shape::Sphere)); },
             .icon = "box"},
            {.label = "Plane",
             .action = [this, create] { create("Plane", mesh_components(m_editor.resources(), Shape::Plane)); },
             .icon = "box"},
            {.label = "Screen", .action = [create] { create("Screen", screen_components()); }, .icon = "monitor"},
            {},
            {.label = "Import a model...",
             .action = [this] { m_editor.open_file_dialog(FileRequest::Model); },
             .icon = "download"},
        };
        if (entity.is_valid()) {
            std::vector<MenuItem> own{
                {.label = "Add inside", .items = std::move(items)},
                {},
                {.label = "Delete",
                 .action =
                     [this, entity] {
                         m_editor.commands().push(std::make_unique<DestroyEntityCommand>(
                             m_editor.scene().world(), entity, "Delete " + std::string{entity.name()}));
                     },
                 .shortcut = {.key = platform::KeyCode::Delete},
                 .icon = "trash-2"},
            };
            items = std::move(own);
        }
        m_popups.open_menu(at, items);
    }
} // namespace star::editor
