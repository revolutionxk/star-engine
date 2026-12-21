#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "star/project/project.hpp"

namespace star::editor {
    [[nodiscard]] std::optional<std::string> import_asset(const project::Project& project,
                                                          const std::filesystem::path& source, std::string_view folder,
                                                          const std::vector<std::filesystem::path>& dependencies = {});
} // namespace star::editor
