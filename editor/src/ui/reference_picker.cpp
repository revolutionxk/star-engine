#include "reference_picker.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <numeric>
#include <ranges>
#include <utility>

#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Input.h>

#include "../core/asset_kinds.hpp"
#include "../core/asset_label.hpp"
#include "../core/text.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../studio/thumbnails.hpp"
#include "popups.hpp"
#include "star/platform/system.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr int ROW_HEIGHT = 34;
    constexpr int MOST_ROWS = 9;
    constexpr const char* FIRST_MESH = "#m0_p0";
    constexpr std::array SHAPES{"__default_cube", "__default_sphere", "__default_capsule", "__default_plane"};

    ReferencePicker::ReferencePicker(ui::Model& model, EditorWindow& editor, Popups& popups, Thumbnails& thumbnails)
        : m_editor(editor), m_popups(popups), m_thumbnails(thumbnails) {
        m_rows.show_in(model, "rows");
        model.show("query", m_query);
        model.show("chosen", m_chosen);
        model.show("height", m_height);
        model.show("has_aim", m_has_aim);
        model.on("key", [this](const int key) { press(key); });
        model.on("point", [this](const int index) { m_chosen = m_rows.first() + index; });
        model.on("choose", [this](const int index) { choose(m_rows.first() + index); });
        model.on("aim", [this] {
            const auto* asker = m_asker;
            const auto slot = m_slot;
            m_popups.close_all();
            aim(asker, slot);
        });
    }

    void ReferencePicker::open(const void* asker, const Vector2& at, const Slot& slot, const std::string& current) {
        m_popups.close_all();
        m_editor.entity_request().cancel();
        m_asker = asker;
        m_slot = slot;
        m_current = current;
        m_has_aim = slot.kind == Slot::Kind::Entity;
        m_query = std::string{};
        collect();
        search();
        m_height = std::clamp(static_cast<int>(m_found.size()), 1, MOST_ROWS) * ROW_HEIGHT;

        auto& view = m_popups.open_view("references", at, [this] {
            m_asker = nullptr;
            m_slot = {};
        });
        view.GetOwnerDocument()->UpdateDocument();
        view.QuerySelector("input")->Focus();
    }

    void ReferencePicker::open_menu(const void* asker, const Vector2& at, const Slot& slot,
                                    const std::string& current) {
        const bool is_asset = slot.kind != Slot::Kind::Entity && !current.empty() && !resources::is_builtin(current);
        std::vector<MenuItem> items{
            {.label = "Choose...", .action = [=, this] { open(asker, at, slot, current); }, .icon = "search"}};
        if (slot.kind == Slot::Kind::Entity)
            items.push_back(
                {.label = "Click it in the scene", .action = [=, this] { aim(asker, slot); }, .icon = "crosshair"});
        items.emplace_back();
        if (is_asset)
            items.push_back({.label = "Show in Content", .action = [this, current] {
                                 m_editor.events().publish(AssetShown{current.substr(0, current.find('#'))});
                             }});
        if (slot.show)
            items.push_back({.label = "Go to it", .action = slot.show, .enabled = !current.empty()});
        items.push_back({.label = "Copy the name",
                         .action = [current] { platform::set_clipboard_text(current); },
                         .icon = "copy",
                         .enabled = !current.empty()});
        items.push_back(
            {.label = "Clear", .action = slot.clear, .icon = "x", .enabled = slot.clear && !current.empty()});
        m_popups.open_menu(at, items);
    }

    void ReferencePicker::aim(const void* asker, const Slot& slot) {
        m_editor.entity_request().ask(
            asker, [accept = slot.accept](const ecs::Entity& entity) { accept(std::to_string(entity.id())); });
    }

    void ReferencePicker::leave(const void* asker) {
        if (m_asker == asker)
            m_popups.close_all();
        if (is_aiming_for(asker))
            m_editor.entity_request().cancel();
    }

    bool ReferencePicker::is_aiming_for(const void* asker) const {
        return m_editor.entity_request().is_from(asker);
    }

    void ReferencePicker::collect() {
        m_candidates.clear();
        if (m_slot.clear)
            m_candidates.push_back({.label = "None", .icon = "x", .color = "a"});
        if (m_slot.kind == Slot::Kind::Entity) {
            add_entities(m_editor.scene().root(), {});
            return;
        }
        if (m_slot.kind == Slot::Kind::Mesh)
            for (const auto* shape : SHAPES) {
                auto label = asset_label(shape);
                label.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(label.front())));
                m_candidates.push_back({shape, std::move(label), "Simple shape", "box", "o"});
            }
        add_assets();
    }

    void ReferencePicker::add_entities(const ecs::Entity& parent, const std::string& where) {
        for (const auto& entity : parent.children()) {
            const auto visual = visual_of(entity);
            const std::string name{entity.name()};
            m_candidates.push_back(
                {std::to_string(entity.id()), name.empty() ? "Unnamed" : name, where, visual.icon, visual.star_class});
            add_entities(entity, where.empty() ? name : where + " / " + name);
        }
    }

    void ReferencePicker::add_assets() {
        const auto* project = m_editor.projects().active();
        if (!project)
            return;
        const auto first = static_cast<std::ptrdiff_t>(m_candidates.size());
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it{project->assets_dir(), ec}, end; !ec && it != end;
             it.increment(ec)) {
            const auto& file = it->path();
            const auto asset = project->to_relative(file);
            if (it->is_directory(ec) || file.filename().string().starts_with('.') || !m_slot.takes(asset.string()))
                continue;
            if (m_slot.kind == Slot::Kind::Mesh) {
                add_meshes(file, asset.generic_string());
                continue;
            }
            const auto visual = visual_of_file(file.filename().string(), false);
            m_candidates.push_back({asset.generic_string(), file.stem().string(), asset.parent_path().generic_string(),
                                    visual.icon, visual.star_class});
        }
        std::ranges::stable_sort(m_candidates.begin() + first, m_candidates.end(), {},
                                 [](const Candidate& candidate) { return lowercase(candidate.label); });
    }

    void ReferencePicker::add_meshes(const std::filesystem::path& file, const std::string& asset) {
        const auto meta = resources::read_asset_meta(file);
        std::vector<std::string> meshes;
        if (meta)
            std::ranges::copy_if(meta->parts, std::back_inserter(meshes), [](const std::string& part) {
                return part.starts_with("#m") && part.size() > 2 && part[2] >= '0' && part[2] <= '9';
            });
        if (meshes.empty())
            meshes.emplace_back(FIRST_MESH);
        const auto where = std::filesystem::path{asset}.parent_path().generic_string();
        for (const auto& mesh : meshes)
            m_candidates.push_back({asset + mesh,
                                    file.stem().string() + (meshes.size() > 1 ? " " + mesh.substr(1) : std::string{}),
                                    where, "box", "o"});
    }

    void ReferencePicker::search() {
        m_searched = *m_query;
        if (m_searched.empty()) {
            m_found.resize(m_candidates.size());
            std::iota(m_found.begin(), m_found.end(), std::size_t{0});
        } else {
            std::vector<std::pair<int, std::size_t>> ranked;
            for (std::size_t i = 0; i < m_candidates.size(); ++i)
                if (const int points = match_score(m_candidates[i].label, m_searched); points >= 0)
                    ranked.emplace_back(-points, i);
            std::ranges::stable_sort(ranked, {}, &std::pair<int, std::size_t>::first);
            m_found.clear();
            std::ranges::copy(ranked | std::views::values, std::back_inserter(m_found));
        }
        const auto current =
            std::ranges::find(m_found, m_current, [this](const std::size_t i) { return m_candidates[i].name; });
        const bool starts_there = m_searched.empty() && current != m_found.end();
        m_chosen = starts_there ? static_cast<int>(current - m_found.begin()) : 0;
        show_rows();
        m_rows.scroll_to(*m_chosen);
    }

    void ReferencePicker::show_rows() {
        m_seen_pictures = m_thumbnails.revision();
        m_rows.set(m_found.size(), [this](const std::size_t index) { return row_at(index); });
    }

    ReferencePicker::Row ReferencePicker::row_at(const std::size_t index) const {
        const auto& candidate = m_candidates[m_found[index]];
        Row row{.label = candidate.label,
                .where = candidate.where,
                .icon = "/icons/" + candidate.icon + ".svg",
                .color = candidate.color,
                .is_current = m_slot.kind != Slot::Kind::Entity && candidate.name == m_current};
        if (m_slot.kind == Slot::Kind::Asset && !candidate.name.empty())
            row.picture = m_thumbnails.picture_of(m_editor.projects().active()->resolve(candidate.name));
        return row;
    }

    void ReferencePicker::press(const int key) {
        const int count = static_cast<int>(m_found.size());
        if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER) {
            choose(*m_chosen);
        } else if (count > 0 && (key == Rml::Input::KI_DOWN || key == Rml::Input::KI_UP)) {
            m_chosen = (*m_chosen + (key == Rml::Input::KI_DOWN ? 1 : count - 1)) % count;
            m_rows.scroll_to(*m_chosen);
        }
    }

    void ReferencePicker::choose(const int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= m_found.size())
            return;
        const auto name = m_candidates[m_found[static_cast<std::size_t>(index)]].name;
        const auto slot = m_slot;
        m_popups.close_all();
        if (name.empty())
            slot.clear();
        else
            slot.accept(name);
    }

    void ReferencePicker::update() {
        if (!m_asker)
            return;
        if (m_searched != *m_query)
            search();
        else if (m_seen_pictures != m_thumbnails.revision())
            show_rows();
    }
} // namespace star::editor
