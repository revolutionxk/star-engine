#include "palette.hpp"

#include <algorithm>
#include <filesystem>
#include <ranges>

#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Input.h>

#include "../core/text.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "popups.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr std::size_t MOST_ANSWERS = 9;

    Palette::Palette(ui::Model& model, EditorWindow& editor, Popups& popups, std::vector<platform::Menu> menus)
        : m_editor(editor), m_popups(popups), m_menus(std::move(menus)) {
        model.show("query", m_query);
        model.show("chosen", m_chosen);
        model.show("answers", m_answers);
        model.on("key", [this](const int key) { press(key); });
        model.on("choose", [this](const int index) { m_chosen = index; });
        model.on("run", [this](const int index) { run(index); });
    }

    void Palette::open() {
        if (m_is_open || !m_popups.can_dismiss_top())
            return;
        m_popups.close_all();
        m_is_open = true;
        m_candidates.clear();
        for (const auto& menu : m_menus)
            add_items(menu.items(), menu.title);
        add_entities(m_editor.scene().root());
        add_files();
        m_query = std::string{};
        search();

        auto& sheet = m_popups.open_sheet("palette", true, [this] { m_is_open = false; });
        sheet.GetOwnerDocument()->UpdateDocument();
        sheet.QuerySelector("input")->Focus();
    }

    void Palette::add_items(const std::vector<platform::MenuItem>& items, const std::string& where) {
        for (const auto& item : items) {
            if (!item.enabled || item.label.empty())
                continue;
            if (!item.items.empty())
                add_items(item.items, where + " / " + item.label);
            else
                m_candidates.push_back({item.label, where, platform::describe(item.shortcut),
                                        item.icon.empty() ? "command" : item.icon, "a", item.action});
        }
    }

    void Palette::add_entities(const ecs::Entity& parent) {
        for (const auto& entity : parent.children()) {
            const auto visual = visual_of(entity);
            m_candidates.push_back(
                {std::string{entity.name()}, "Entity", {}, visual.icon, visual.star_class, [this, entity] {
                     m_editor.selection().select(entity);
                 }});
            add_entities(entity);
        }
    }

    void Palette::add_files() {
        const auto* project = m_editor.projects().active();
        if (!project)
            return;
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it{project->assets_dir(), ec}, end; !ec && it != end;
             it.increment(ec)) {
            const auto& path = it->path();
            const auto name = path.filename().string();
            if (it->is_directory(ec) || name.starts_with('.') || path.extension() == resources::META_EXTENSION)
                continue;
            const auto visual = visual_of_file(name, false);
            const auto asset = project->to_relative(path);
            m_candidates.push_back(
                {name, asset.parent_path().generic_string(), {}, visual.icon, visual.star_class, [this, path] {
                     m_editor.open_asset(path);
                 }});
        }
    }

    void Palette::search() {
        m_searched = *m_query;
        std::vector<std::pair<int, std::size_t>> ranked;
        for (std::size_t i = 0; i < m_candidates.size(); ++i)
            if (const int points = match_score(m_candidates[i].label, m_searched); points >= 0)
                ranked.emplace_back(-points, i);
        std::ranges::stable_sort(ranked, {}, &std::pair<int, std::size_t>::first);

        m_found.clear();
        std::vector<Answer> answers;
        for (const auto index : ranked | std::views::values | std::views::take(MOST_ANSWERS)) {
            const auto& candidate = m_candidates[index];
            m_found.push_back(index);
            answers.push_back({candidate.label, candidate.where, candidate.keys, "/icons/" + candidate.icon + ".svg",
                               candidate.color});
        }
        m_answers = std::move(answers);
        m_chosen = 0;
    }

    void Palette::press(const int key) {
        const int count = static_cast<int>(m_found.size());
        if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER)
            run(*m_chosen);
        else if (count > 0 && (key == Rml::Input::KI_DOWN || key == Rml::Input::KI_UP))
            m_chosen = (*m_chosen + (key == Rml::Input::KI_DOWN ? 1 : count - 1)) % count;
    }

    void Palette::run(const int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= m_found.size())
            return;
        const auto action = m_candidates[m_found[static_cast<std::size_t>(index)]].action;
        m_popups.close_all();
        if (action)
            action();
    }

    void Palette::update() {
        if (m_is_open && m_searched != *m_query)
            search();
    }
} // namespace star::editor
