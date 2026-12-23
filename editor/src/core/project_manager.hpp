#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "star/project/project.hpp"

namespace star::editor {
    class ProjectManager {
      public:
        ProjectManager();

        [[nodiscard]] const project::Project* active() const noexcept {
            return m_active ? &*m_active : nullptr;
        }

        [[nodiscard]] Result<void, project::ProjectError> open(const std::filesystem::path& path);
        [[nodiscard]] Result<void, project::ProjectError> create(const std::filesystem::path& parent_dir,
                                                                 std::string_view name);
        [[nodiscard]] Result<void, project::ProjectError> set_default_scene(const std::filesystem::path& path);
        [[nodiscard]] project::GameSettings& settings() noexcept {
            return m_active->settings();
        }

        [[nodiscard]] Result<void, project::ProjectError> save() const;

        [[nodiscard]] const std::vector<std::filesystem::path>& recent() const {
            return m_recent;
        }

        [[nodiscard]] static std::filesystem::path default_projects_dir();

        [[nodiscard]] static std::filesystem::path config_dir();

      private:
        void activate(project::Project project);
        void remember(const std::filesystem::path& root);
        void load_recent();
        void save_recent() const;
        static std::filesystem::path recent_file();

        std::optional<project::Project> m_active;
        std::vector<std::filesystem::path> m_recent;
    };
} // namespace star::editor
