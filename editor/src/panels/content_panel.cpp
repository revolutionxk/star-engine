#include "content_panel.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <optional>
#include <utility>

#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"
#include "star/platform/system.hpp"
#include "star/project/project.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_READS = 0.5f;
    constexpr std::uintmax_t LARGEST_PREVIEW = 4u * 1024 * 1024;
    constexpr std::array<std::string_view, 4> PICTURES{".png", ".jpg", ".jpeg", ".tga"};

    static std::string lowercase(std::string text) {
        std::ranges::transform(text, text.begin(),
                               [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    static std::optional<std::string> material_look(const std::filesystem::path& file) {
        const auto document = read_json(file);
        const auto material = document ? document->find("star_material") : nlohmann::json::const_iterator{};
        if (!document || material == document->end() || !material->is_object())
            return std::nullopt;
        const auto color = material->find("albedo_color");
        if (color == material->end() || !color->is_object())
            return std::nullopt;

        const auto number = [](const nlohmann::json& owner, const char* key) {
            const auto it = owner.find(key);
            return it != owner.end() && it->is_number() ? it->get<f32>() : 0.0f;
        };
        const Vector3 tint{number(*color, "x"), number(*color, "y"), number(*color, "z")};
        const f32 metal = number(*material, "metallic");
        const auto shade = [&tint](const f32 light, const f32 white) {
            const auto channel = [&](const f32 value) { return std::sqrt(value) * light + white; };
            return ui::css_color({channel(tint.x), channel(tint.y), channel(tint.z), 1.0f});
        };
        return "radial-gradient(circle farthest-corner at 34% 28%, " + shade(1.0f, 0.25f + 0.35f * metal) + ", " +
               shade(0.95f - 0.35f * metal, 0.0f) + " 40%, " + shade(0.35f, 0.0f) + ")";
    }

    void ContentPanel::show_in(ui::Model& model) {
        model.show("search", m_search);
        model.show("hint", m_hint);
        model.show("selected", m_selected);
        model.show("crumbs", m_crumbs);
        model.show("items", m_items);

        const auto file = [this](const int index) -> const File& { return m_files[static_cast<std::size_t>(index)]; };
        model.on("go_to", [this](const int crumb) { go_to(m_trail[static_cast<std::size_t>(crumb)]); });
        model.on("press", [this, file](Rml::Event& event, const int index, const int button) {
            constexpr int RIGHT_BUTTON = 1;
            if (button != RIGHT_BUTTON)
                return;
            m_selected = file(index).path.filename().string();
            open_menu(ui::mouse_of(event), file(index));
        });
        model.on("select", [this, file](const int index) {
            const auto& path = file(index).path;
            m_selected = path.filename().string();
            if (path.extension() == project::layout::MATERIAL_EXTENSION)
                m_editor.selection().select_material(m_editor.projects().active()->to_relative(path).generic_string());
        });
        model.on("open", [this, file](const int index) { open(File{file(index)}); });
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
            item.look = material_look(file.path).value_or("");
        return item;
    }

    void ContentPanel::open(const File& file) {
        const auto extension = lowercase(file.path.extension().string());
        if (file.is_folder)
            go_to(file.path);
        else if (extension == project::layout::SCENE_EXTENSION)
            m_editor.open_scene(file.path);
        else if (extension == ".glb" || extension == ".gltf")
            m_editor.import_model(file.path);
        else if (extension == ".hdr")
            m_editor.load_environment(file.path);
    }

    void ContentPanel::open_menu(const Vector2& at, const File& file) {
        const auto extension = lowercase(file.path.extension().string());
        const char* verb = file.is_folder                                  ? "Open"
                           : extension == project::layout::SCENE_EXTENSION ? "Open scene"
                           : extension == ".glb" || extension == ".gltf"   ? "Add to the scene"
                           : extension == ".hdr"                           ? "Use as environment"
                                                                           : nullptr;
        std::vector<MenuItem> items;
        if (verb)
            items.push_back({.label = verb, .action = [this, file] { open(file); }});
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
