#include "project_manager.hpp"

#include <cstdlib>

#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"

namespace star::editor {
    constexpr std::size_t MAX_RECENT = 10;

    static std::filesystem::path env_path(const char* name) {
        if (const char* value = std::getenv(name); value && *value)
            return std::filesystem::path{value};
        return {};
    }

    ProjectManager::ProjectManager() {
        load_recent();
    }

    Result<void, project::ProjectError> ProjectManager::open(const std::filesystem::path& path) {
        return project::Project::load(path).transform(
            [this](project::Project project) { activate(std::move(project)); });
    }

    Result<void, project::ProjectError> ProjectManager::create(const std::filesystem::path& parent_dir,
                                                               const std::string_view name) {
        return project::Project::create(parent_dir, name).transform([this](project::Project project) {
            activate(std::move(project));
        });
    }

    Result<void, project::ProjectError> ProjectManager::set_default_scene(const std::filesystem::path& path) {
        if (!m_active)
            return {};
        auto name = m_active->to_relative(path).generic_string();
        if (name == m_active->default_scene())
            return {};
        m_active->set_default_scene(std::move(name));
        return m_active->save();
    }

    void ProjectManager::set_physics_rate(const u32 steps_per_second) {
        if (m_active)
            m_active->set_physics_rate(steps_per_second);
    }

    Result<void, project::ProjectError> ProjectManager::save() const {
        return m_active ? m_active->save() : Result<void, project::ProjectError>{};
    }

    void ProjectManager::activate(project::Project project) {
        m_active = std::move(project);
        remember(m_active->root());
    }

    void ProjectManager::remember(const std::filesystem::path& root) {
        std::erase(m_recent, root);
        m_recent.insert(m_recent.begin(), root);
        if (m_recent.size() > MAX_RECENT)
            m_recent.resize(MAX_RECENT);
        save_recent();
    }

    std::filesystem::path ProjectManager::config_dir() {
#ifdef _WIN32
        std::filesystem::path base = env_path("LOCALAPPDATA");
#else
        std::filesystem::path base = env_path("XDG_CONFIG_HOME");
        if (base.empty()) {
            if (const auto home = env_path("HOME"); !home.empty())
                base = home / ".config";
        }
#endif
        if (base.empty())
            base = std::filesystem::current_path();
        return base / "StarEngine";
    }

    std::filesystem::path ProjectManager::recent_file() {
        return config_dir() / "recent_projects.json";
    }

    std::filesystem::path ProjectManager::default_projects_dir() {
#ifdef _WIN32
        if (const auto home = env_path("USERPROFILE"); !home.empty())
            return home / "Documents" / "StarProjects";
#else
        if (const auto home = env_path("HOME"); !home.empty())
            return home / "StarProjects";
#endif
        return std::filesystem::current_path() / "StarProjects";
    }

    void ProjectManager::load_recent() {
        const auto document = read_json(recent_file());
        if (!document || !document->is_array())
            return;

        for (const auto& entry : *document) {
            if (!entry.is_string())
                continue;
            std::filesystem::path root = entry.get<std::string>();
            std::error_code ec;
            if (std::filesystem::exists(root, ec))
                m_recent.push_back(std::move(root));
        }
    }

    void ProjectManager::save_recent() const {
        auto document = nlohmann::json::array();
        for (const auto& root : m_recent)
            document.push_back(root.generic_string());
        if (const auto error = write_file(recent_file(), document.dump(2)))
            STAR_LOG_WARN(LogCategory::Editor, "The recent projects were not saved. {}", error.message());
    }
} // namespace star::editor
