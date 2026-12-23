#include "content_panel.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/core/logger.hpp"
#include "star/core/text.hpp"
#include "star/platform/system.hpp"
#include "star/project/project.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/scene/scene.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_READS = 0.5f;
    constexpr std::uintmax_t LARGEST_PREVIEW = 4u * 1024 * 1024;
    constexpr std::array<std::string_view, 4> PICTURES{".png", ".jpg", ".jpeg", ".tga"};

    void ContentPanel::show_in(ui::Model& model) {
        model.show("search", m_search);
        model.show("hint", m_hint);
        model.show("selected", m_selected);
        model.show("crumbs", m_crumbs);
        model.show("items", m_items);

        const auto file = [this](const int index) -> const File& { return m_files[static_cast<std::size_t>(index)]; };
        model.on("go_to", [this](const int crumb) { go_to(m_trail[static_cast<std::size_t>(crumb)]); });
        model.on("press", [this, file](Rml::Event& event, const int index, const int button) {
            if (button != ui::RIGHT_BUTTON)
                return;
            m_selected = file(index).path.filename().string();
            open_menu(ui::mouse_of(event), file(index));
        });
        model.on("select", [this, file](const int index) {
            const auto& path = file(index).path;
            m_selected = path.filename().string();
            if (path.extension() == project::layout::MATERIAL_EXTENSION ||
                path.extension() == project::layout::SOUND_EXTENSION)
                m_editor.selection().select_asset(m_editor.projects().active()->to_relative(path).generic_string());
        });
        model.on("open", [this, file](const int index) { open(File{file(index)}); });
        model.on("drop", [this](Rml::Event& event) {
            const auto dropped = ui::dragged(event, "entity");
            const auto entity = m_editor.scene().world().entity(dropped.empty() ? 0 : std::stoull(dropped));
            if (!entity.is_valid())
                return;
            m_editor.create_prefab(entity, m_folder == m_root ? std::filesystem::path{} : m_folder);
            m_is_stale = true;
        });
    }

    void ContentPanel::update(const f32 delta_time) {
        const auto* project = m_editor.projects().active();
        const auto root = project ? project->assets_dir() : std::filesystem::path{};
        if (root != m_root) {
            m_root = root;
            go_to(root);
        }

        m_since_read += delta_time;
        m_is_stale |= m_last_search != *m_search;
        if (!is_visible() || (!m_is_stale && m_since_read < SECONDS_BETWEEN_READS))
            return;
        m_since_read = 0.0f;
        m_last_search = *m_search;
        std::error_code ec;
        if (!m_root.empty() && !std::filesystem::is_directory(m_folder, ec))
            go_to(m_root);

        auto files = read_folder();
        if (!std::exchange(m_is_stale, false) && files == m_files)
            return;
        m_files = std::move(files);
        std::vector<Item> items;
        for (const auto& file : m_files)
            items.push_back(item_of(file));
        m_items = std::move(items);
        m_hint = !m_files.empty()    ? ""
                 : m_search->empty() ? "This folder is empty. Drop files here, or import a model from the File menu."
                                     : "Nothing here has this name.";
    }

    std::vector<ContentPanel::File> ContentPanel::read_folder() const {
        const auto wanted = lowercase(*m_search);
        std::vector<File> files;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(m_folder, ec)) {
            const auto name = entry.path().filename().string();
            if (name.starts_with('.') || entry.path().extension() == resources::META_EXTENSION)
                continue;
            if (!wanted.empty() && !lowercase(name).contains(wanted))
                continue;
            files.push_back({entry.path(), entry.is_directory(ec), entry.last_write_time(ec)});
        }
        std::ranges::sort(files, [](const File& a, const File& b) {
            return std::pair{!a.is_folder, a.path} < std::pair{!b.is_folder, b.path};
        });
        return files;
    }

    void ContentPanel::go_to(std::filesystem::path folder) {
        m_folder = std::move(folder);
        m_is_stale = true;
        m_selected = std::string{};

        m_trail.clear();
        for (auto step = m_folder; !m_root.empty() && step != m_root.parent_path() && step.has_relative_path();
             step = step.parent_path())
            m_trail.push_back(step);
        std::ranges::reverse(m_trail);
        std::vector<std::string> crumbs;
        for (const auto& step : m_trail)
            crumbs.push_back(step.filename().string());
        m_crumbs = std::move(crumbs);
    }

    ContentPanel::Item ContentPanel::item_of(const File& file) const {
        const auto name = file.path.filename().string();
        const auto asset = m_editor.projects().active()->to_relative(file.path).generic_string();
        const auto visual = visual_of_file(name, file.is_folder);
        Item item{.name = name,
                  .label = file.is_folder ? name : file.path.stem().string(),
                  .asset = asset,
                  .icon = std::string{"/icons/"} + visual.icon + ".svg",
                  .color = visual.star_class};

        const auto extension = lowercase(file.path.extension().string());
        const bool is_picture = std::ranges::contains(PICTURES, extension);
        std::error_code ec;
        if (is_picture && std::filesystem::file_size(file.path, ec) < LARGEST_PREVIEW && !ec)
            item.picture = "/" + asset;
        else if (name.ends_with(project::layout::MATERIAL_EXTENSION))
            item.look = look_of_material(file.path);
        return item;
    }

    void ContentPanel::open(const File& file) {
        if (file.is_folder)
            go_to(file.path);
        else
            m_editor.open_asset(file.path);
    }

    void ContentPanel::open_menu(const Vector2& at, const File& file) {
        const auto extension = lowercase(file.path.extension().string());
        const auto name = file.path.filename().string();
        const char* verb =
            file.is_folder                                   ? "Open"
            : extension == project::layout::PREFAB_EXTENSION ? "Open prefab"
            : extension == project::layout::SCENE_EXTENSION  ? "Open scene"
            : extension == ".glb" || extension == ".gltf"    ? "Add to the scene"
            : extension == ".hdr"                            ? "Use as environment"
            : resources::is_sound(name)                      ? "Play"
            : extension == project::layout::SHADER_EXTENSION || extension == project::layout::GRAPH_EXTENSION ? "Edit"
                                                                                                              : nullptr;
        std::vector<MenuItem> items;
        if (verb)
            items.push_back({.label = verb, .action = [this, file] { open(file); }});
        if (extension == ".glb" || extension == ".gltf")
            items.push_back({.label = "New animation graph", .action = [this, file] {
                                 const auto* project = m_editor.projects().active();
                                 const resources::AssetId rig{.name = project->to_relative(file.path).generic_string() +
                                                                      "#rig"};
                                 if (const auto asset = m_editor.create_graph(rig); !asset.empty())
                                     m_editor.open_asset(project->resolve(asset));
                             }});
        if (resources::is_sound_file(name))
            items.push_back({.label = "New sound with this file", .action = [this, file] {
                                 const auto* project = m_editor.projects().active();
                                 const auto clip = project->to_relative(file.path).generic_string();
                                 if (auto asset = m_editor.create_sound(clip); !asset.empty())
                                     m_editor.selection().select_asset(std::move(asset));
                             }});
        items.push_back({.label = "Show in folder", .action = [file] { platform::show_file(file.path); }});
        items.emplace_back();
        items.push_back({.label = "Move to the trash", .action = [this, file] { discard(file); }, .icon = "trash-2"});
        m_popups.open_menu(at, items);
    }

    void ContentPanel::discard(const File& file) {
        if (!platform::move_to_trash(file.path)) {
            m_editor.notifications().error("The file was not moved to the trash", file.path.filename().string());
            return;
        }
        const auto meta = resources::meta_path_for(file.path);
        std::error_code ec;
        if (std::filesystem::exists(meta, ec) && !platform::move_to_trash(meta))
            STAR_LOG_WARN(LogCategory::Editor, "'{}' was left behind", meta.string());
        m_is_stale = true;
    }
} // namespace star::editor
