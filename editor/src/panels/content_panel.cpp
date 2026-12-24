#include "content_panel.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <RmlUi/Core/Input.h>

#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../studio/studio.hpp"
#include "../studio/thumbnails.hpp"
#include "../ui/popups.hpp"
#include "../ui/script_sheet.hpp"
#include "star/core/logger.hpp"
#include "star/core/text.hpp"
#include "star/platform/system.hpp"
#include "star/project/project.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/scene/scene.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    using platform::KeyCode;

    constexpr f32 SECONDS_BETWEEN_READS = 0.5f;
    constexpr std::uintmax_t LARGEST_PREVIEW = 4u * 1024 * 1024;
    constexpr std::array<std::string_view, 4> PICTURES{".png", ".jpg", ".jpeg", ".tga"};

    ContentPanel::ContentPanel(EditorWindow& editor, Popups& popups, ScriptSheet& scripts, Thumbnails& thumbnails)
        : Panel("Content", "folder-open"), m_editor(editor), m_popups(popups), m_scripts(scripts),
          m_thumbnails(thumbnails) {
        m_editor.events().subscribe<AssetAdded>([this](const AssetAdded& added) { show_asset(added.asset); });
    }

    void ContentPanel::show_asset(const std::string& asset) {
        const auto file = m_editor.projects().active()->resolve(asset);
        go_to(file.parent_path());
        m_selected = file.filename().string();
        m_waits_to_reveal = true;
        m_editor.selection().select_asset(asset);
    }

    void ContentPanel::show_in(ui::Model& model) {
        model.show("search", m_search);
        model.show("hint", m_hint);
        model.show("selected", m_selected);
        model.show("crumbs", m_crumbs);
        model.show("items", m_items);
        model.show("is_renaming", m_is_renaming);
        model.show("new_name", m_new_name);
        show_actions(model);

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
            if (Studio::can_show(path) || path.extension() == project::layout::SOUND_EXTENSION)
                m_editor.selection().select_asset(m_editor.projects().active()->to_relative(path).generic_string());
        });
        model.on("open", [this, file](const int index) { open(File{file(index)}); });
        model.on("drop_on", [this, file](Rml::Event& event, const int index) {
            const auto dropped = ui::dragged(event, "asset");
            if (dropped.empty() || !file(index).is_folder)
                return;
            event.StopPropagation();
            move(m_editor.projects().active()->resolve(dropped), file(index).path);
        });
        model.on("drop_on_crumb", [this](Rml::Event& event, const int crumb) {
            if (const auto dropped = ui::dragged(event, "asset"); !dropped.empty())
                move(m_editor.projects().active()->resolve(dropped), m_trail[static_cast<std::size_t>(crumb)]);
        });
        model.on("drop", [this](Rml::Event& event) {
            const auto dropped = ui::dragged(event, "entity");
            const auto entity = m_editor.scene().world().entity(dropped.empty() ? 0 : std::stoull(dropped));
            if (!entity.is_valid())
                return;
            m_editor.create_prefab(entity, m_folder == m_root ? std::filesystem::path{} : m_folder);
            m_is_stale = true;
        });
    }

    void ContentPanel::show_actions(ui::Model& model) {
        model.on("press_empty", [this](Rml::Event& event, const int button) {
            if (event.GetTargetElement() != event.GetCurrentElement())
                return;
            finish_renaming(true);
            m_selected = std::string{};
            if (button == ui::RIGHT_BUTTON)
                open_folder_menu(ui::mouse_of(event));
        });
        model.on("create", [this](Rml::Event& event) {
            auto& button = *event.GetCurrentElement();
            const auto origin = ui::origin_of(button);
            open_folder_menu({origin.x, origin.y + ui::size_of(button).y});
        });
        model.on("rename_key", [this](Rml::Event& event, const int key) {
            event.StopPropagation();
            if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER)
                finish_renaming(true);
            else if (key == Rml::Input::KI_ESCAPE)
                finish_renaming(false);
        });
        model.on("rename_done", [this] { finish_renaming(true); });
    }

    void ContentPanel::attach(Rml::Element& root) {
        m_element = &root;
    }

    const ContentPanel::File* ContentPanel::selected_file() const {
        const auto it =
            std::ranges::find(m_files, *m_selected, [](const File& file) { return file.path.filename().string(); });
        return it != m_files.end() ? &*it : nullptr;
    }

    bool ContentPanel::press(const platform::KeyCode key) {
        if (*m_is_renaming)
            return false;
        if (key == KeyCode::Backspace && m_folder != m_root) {
            go_to(m_folder.parent_path());
            return true;
        }
        const auto* selected = selected_file();
        if (!selected)
            return false;
        if (key == KeyCode::F2)
            start_renaming(selected->path);
        else if (key == KeyCode::Delete)
            discard(File{*selected});
        else if (key == KeyCode::Enter)
            open(File{*selected});
        else
            return false;
        return true;
    }

    void ContentPanel::update(const f32 delta_time) {
        const auto* project = m_editor.projects().active();
        const auto root = project ? project->assets_dir() : std::filesystem::path{};
        if (root != m_root) {
            m_root = root;
            go_to(root);
        }

        if (m_waits_for_name)
            place_name_input();

        if (m_waits_to_reveal)
            reveal_selected();
        m_since_read += delta_time;
        m_is_stale |= m_last_search != *m_search;
        m_is_stale |= std::exchange(m_seen_pictures, m_thumbnails.revision()) != m_thumbnails.revision();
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
                 : m_search->empty() ? "This folder is empty. Right click to create something, or drop files here."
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
        m_thumbnails.forget_requests();
        m_editor.set_import_folder(
            m_folder == m_root ? std::string{} : m_folder.lexically_relative(m_root.parent_path()).generic_string());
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
        else if (auto shot = m_thumbnails.picture_of(file.path); !shot.empty())
            item.shot = std::move(shot);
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
        const char* verb = file.is_folder                                   ? "Open"
                           : extension == project::layout::PREFAB_EXTENSION ? "Open prefab"
                           : extension == project::layout::SCENE_EXTENSION  ? "Open scene"
                           : extension == ".glb" || extension == ".gltf"    ? "Add to the scene"
                           : extension == ".hdr"                            ? "Use as environment"
                           : resources::is_sound(name)                      ? "Play"
                           : extension == project::layout::SHADER_EXTENSION ||
                                   extension == project::layout::GRAPH_EXTENSION ||
                                   extension == project::layout::MATERIAL_EXTENSION
                               ? "Edit"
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
        if (file.is_folder)
            items.push_back({.label = "Create inside", .icon = "plus", .items = create_items(file.path)});
        if (!items.empty())
            items.emplace_back();
        items.push_back({.label = "Rename",
                         .action = [this, file] { start_renaming(file.path); },
                         .shortcut = {.key = KeyCode::F2}});
        if (!file.is_folder)
            items.push_back({.label = "Duplicate", .action = [this, file] { duplicate(file.path); }, .icon = "copy"});
        items.push_back({.label = "Copy the path", .action = [this, file] {
                             const auto* project = m_editor.projects().active();
                             platform::set_clipboard_text(project->to_relative(file.path).generic_string());
                         }});
        items.push_back({.label = "Show in folder", .action = [file] { platform::show_file(file.path); }});
        items.emplace_back();
        items.push_back({.label = "Move to the trash",
                         .action = [this, file] { discard(file); },
                         .shortcut = {.key = KeyCode::Delete},
                         .icon = "trash-2"});
        m_popups.open_menu(at, items);
    }

    std::vector<MenuItem> ContentPanel::create_items(const std::filesystem::path& folder) {
        std::vector<MenuItem> items;
        for (const auto& [kind, label, icon] : new_file_offers()) {
            items.push_back({.label = label, .action = [this, kind, folder] { create(kind, folder); }, .icon = icon});
            if (kind == NewFile::Folder)
                items.emplace_back();
        }
        return items;
    }

    void ContentPanel::open_folder_menu(const Vector2& at) {
        if (m_root.empty())
            return;
        auto items = create_items(m_folder);
        items.push_back(
            {.label = "New C# script...", .action = [this, at] { m_scripts.open(at, {}); }, .icon = "file-code"});
        items.emplace_back();
        items.push_back({.label = "Import a model...",
                         .action = [this] { m_editor.open_file_dialog(FileRequest::Model); },
                         .icon = "download"});
        items.push_back(
            {.label = "Show in folder", .action = [folder = m_folder] { platform::show_file(folder / "."); }});
        m_popups.open_menu(at, items);
    }

    void ContentPanel::create(const NewFile kind, const std::filesystem::path& folder) {
        const auto created = create_file(kind, folder, m_editor.resources());
        if (!created) {
            m_editor.notifications().error("It was not created", created.error());
            return;
        }
        if (folder != m_folder)
            go_to(folder);
        start_renaming(*created);
    }

    void ContentPanel::start_renaming(const std::filesystem::path& file) {
        std::error_code ec;
        m_search = std::string{};
        m_selected = file.filename().string();
        m_renamed = file;
        m_new_name = (std::filesystem::is_directory(file, ec) ? file.filename() : file.stem()).string();
        m_is_renaming = true;
        m_waits_for_name = true;
        m_is_stale = true;
    }

    void ContentPanel::place_name_input() {
        auto* input =
            rmlui_dynamic_cast<Rml::ElementFormControlInput*>(m_element->QuerySelector(".shelf > input.rename"));
        auto* label = m_element->QuerySelector(".asset.selected .file");
        if (!input || !input->IsClassSet("open") || !label)
            return;
        m_waits_for_name = false;
        label->GetParentNode()->ScrollIntoView(Rml::ScrollAlignment::Nearest);
        auto& shelf = *input->GetParentNode();
        const auto place = ui::origin_of(*label) - ui::origin_of(shelf);
        input->SetProperty(Rml::PropertyId::Left, {place.x + shelf.GetScrollLeft(), Rml::Unit::PX});
        input->SetProperty(Rml::PropertyId::Top, {place.y + shelf.GetScrollTop(), Rml::Unit::PX});
        input->SetProperty(Rml::PropertyId::Width, {ui::size_of(*label).x, Rml::Unit::PX});
        input->Focus();
        input->Select();
    }

    void ContentPanel::reveal_selected() {
        auto* asset = m_element->QuerySelector(".asset.selected");
        if (!asset || asset->GetAttribute<Rml::String>("tip", "") != *m_selected)
            return;
        m_waits_to_reveal = false;
        asset->ScrollIntoView(Rml::ScrollAlignment::Nearest);
    }

    void ContentPanel::finish_renaming(const bool keeps) {
        if (!*m_is_renaming)
            return;
        m_is_renaming = false;
        m_waits_for_name = false;
        if (!keeps || m_new_name->empty())
            return;
        const auto renamed = rename_file(m_renamed, *m_new_name);
        if (!renamed) {
            m_editor.notifications().error("The name was not changed", renamed.error());
            return;
        }
        m_editor.follow_moved_file(m_renamed, *renamed);
        m_selected = renamed->filename().string();
        m_waits_to_reveal = true;
        m_is_stale = true;
    }

    void ContentPanel::duplicate(const std::filesystem::path& file) {
        const auto copy = duplicate_file(file);
        if (copy)
            start_renaming(*copy);
        else
            m_editor.notifications().error("The file was not duplicated", copy.error());
    }

    void ContentPanel::move(const std::filesystem::path& file, const std::filesystem::path& folder) {
        const auto moved = move_file(file, folder);
        if (!moved) {
            m_editor.notifications().error("The file was not moved", moved.error());
            return;
        }
        m_editor.follow_moved_file(file, *moved);
        m_is_stale = true;
    }

    void ContentPanel::discard(const File& file) {
        if (!platform::move_to_trash(file.path)) {
            m_editor.notifications().error("The file was not moved to the trash", file.path.filename().string());
            return;
        }
        const auto* asset = m_editor.selection().asset();
        if (asset && *asset == m_editor.projects().active()->to_relative(file.path).generic_string())
            m_editor.selection().clear();
        const auto meta = resources::meta_path_for(file.path);
        std::error_code ec;
        if (std::filesystem::exists(meta, ec) && !platform::move_to_trash(meta))
            STAR_LOG_WARN(LogCategory::Editor, "'{}' was left behind", meta.string());
        m_is_stale = true;
    }
} // namespace star::editor
