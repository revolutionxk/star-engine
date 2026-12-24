#include "hierarchy_panel.hpp"

#include <algorithm>
#include <utility>

#include "../core/commands/entity_commands.hpp"
#include "../editor_window.hpp"
#include "../ui/create_menu.hpp"
#include "../ui/popups.hpp"
#include "star/core/text.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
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
        model.on("press", [this](Rml::Event& event, const u64 id, const int button) { press(event, id, button); });
        model.on("release", [this](const u64 id) { release(id); });
        model.on("press_empty", [this](Rml::Event& event, const int button) {
            if (event.GetTargetElement() != event.GetCurrentElement())
                return;
            if (button == ui::RIGHT_BUTTON)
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
            else if (const auto asset = ui::dragged(event, "asset"); !asset.empty())
                m_editor.drop_on(entity_of(target), asset);
        });
    }

    void HierarchyPanel::toggle(const u64 id) {
        if (entity_of(id).has_children() && !m_expanded.erase(id))
            m_expanded.insert(id);
    }

    void HierarchyPanel::press(const Rml::Event& event, const u64 id, const int button) {
        auto& selection = m_editor.selection();
        const auto entity = entity_of(id);
        const bool adds = event.GetParameter("ctrl_key", 0) != 0 || event.GetParameter("meta_key", 0) != 0;
        m_waits_release = false;
        if (auto& request = m_editor.entity_request(); request.is_open() && button != ui::RIGHT_BUTTON) {
            request.answer(entity);
            return;
        }
        if (event.GetParameter("shift_key", 0) != 0)
            select_up_to(id);
        else if (adds && button != ui::RIGHT_BUTTON)
            selection.toggle(entity);
        else if (button != ui::RIGHT_BUTTON)
            m_waits_release = true;
        else if (!selection.contains(entity))
            selection.select(entity);
        if (event.GetParameter("shift_key", 0) == 0)
            m_anchor = id;
        if (button == ui::RIGHT_BUTTON)
            open_menu(ui::mouse_of(event), entity);
    }

    void HierarchyPanel::release(const u64 id) {
        if (std::exchange(m_waits_release, false))
            m_editor.selection().select(entity_of(id));
    }

    void HierarchyPanel::select_up_to(const u64 id) {
        const auto& rows = m_rows.all();
        auto from = std::ranges::find(rows, m_anchor, &Row::id);
        const auto to = std::ranges::find(rows, id, &Row::id);
        if (to == rows.end())
            return;
        if (from == rows.end())
            from = to;
        std::vector<ecs::Entity> range;
        for (auto row = std::min(from, to); row <= std::max(from, to); ++row)
            range.push_back(entity_of(row->id));
        if (to < from)
            std::ranges::reverse(range);
        m_editor.selection().select(std::move(range));
    }

    void HierarchyPanel::collect(const ecs::Entity& parent, const u32 depth, std::vector<Row>& rows) const {
        const auto& selection = m_editor.selection();
        const bool is_searching = !m_search->empty();
        for (const auto& entity : parent.children()) {
            const std::string name{entity.name()};
            const bool has_children = entity.has_children();
            const bool is_expanded = !is_searching && m_expanded.contains(entity.id());
            const auto visual = visual_of(entity);
            if (!is_searching || contains_ignoring_case(name, *m_search))
                rows.push_back({.id = entity.id(),
                                .name = name.empty() ? "Unnamed" : name,
                                .is_prefab = scene::instance_of(entity).is_valid(),
                                .icon = std::string{"/icons/"} + visual.icon + ".svg",
                                .color = visual.star_class,
                                .depth = is_searching ? 0 : depth,
                                .has_children = has_children && !is_searching,
                                .is_expanded = is_expanded,
                                .is_selected = selection.contains(entity)});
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
        const auto dragged = entity_of(child);
        const auto target = parent != 0 ? entity_of(parent) : m_editor.scene().root();
        const auto& selection = m_editor.selection();
        auto moved = selection.contains(dragged) ? selection.topmost() : std::vector{dragged};
        std::erase_if(moved, [&](const ecs::Entity& entity) {
            if (!entity.is_valid() || entity.parent() == target)
                return true;
            for (auto above = target; above.is_valid(); above = above.parent())
                if (above == entity)
                    return true;
            return false;
        });
        if (moved.empty())
            return;
        const auto label = "Move " + title_of(moved);
        m_editor.commands().group(label, [&] {
            for (const auto& entity : moved)
                m_editor.commands().push(std::make_unique<ReparentCommand>(entity, target, label));
        });
        if (parent != 0)
            m_expanded.insert(parent);
    }

    void HierarchyPanel::open_menu(const Vector2& at, const ecs::Entity& entity) {
        if (!entity.is_valid()) {
            m_popups.open_menu(at, create_menu(m_editor, m_editor.scene().root()));
            return;
        }
        std::vector<MenuItem> items{
            {.label = "Create inside", .icon = "plus", .items = create_menu(m_editor, entity)},
            {},
            {.label = "Duplicate",
             .action = [this] { m_editor.duplicate_selection(); },
             .shortcut = {.key = platform::KeyCode::D, .command = true},
             .icon = "copy"},
            {.label = "Delete",
             .action = [this] { m_editor.delete_selection(); },
             .shortcut = {.key = platform::KeyCode::Delete},
             .icon = "trash-2"},
        };
        if (auto prefab = prefab_items(entity); !prefab.empty()) {
            items.emplace_back();
            std::ranges::move(prefab, std::back_inserter(items));
        }
        m_popups.open_menu(at, items);
    }

    std::vector<MenuItem> HierarchyPanel::prefab_items(const ecs::Entity& entity) const {
        if (m_editor.play_state() != PlayState::Editing)
            return {};
        const auto instance = scene::instance_of(entity);
        if (!instance.is_valid())
            return {{.label = "Create a prefab",
                     .action = [this, entity] { m_editor.create_prefab(entity); },
                     .icon = "package"}};
        if (instance != entity)
            return {};
        return {{.label = "Open the prefab",
                 .action = [this, entity] { m_editor.open_prefab_of(entity); },
                 .icon = "package"},
                {.label = "Create a variant", .action = [this, entity] { m_editor.create_prefab(entity); }},
                {.label = "Unpack", .action = [this, entity] { m_editor.unpack_prefab(entity); }}};
    }
} // namespace star::editor
