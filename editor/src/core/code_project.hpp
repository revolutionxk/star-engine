#pragma once

#include <filesystem>

namespace star::project {
    class Project;
} // namespace star::project

namespace star::editor {
    void write_code_project(const project::Project& project, const std::filesystem::path& managed_folder,
                            bool has_screens);
} // namespace star::editor
