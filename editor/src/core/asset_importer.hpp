#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/project/project.hpp"

namespace star::editor {
    enum class ImportError : u8 {
        SourceMissing,
        OutsideItsFolder,
        CopyFailed
    };

    [[nodiscard]] std::string_view describe(ImportError error);

    [[nodiscard]] Result<std::string, ImportError>
    import_asset(const project::Project& project, const std::filesystem::path& source, std::string_view folder,
                 const std::vector<std::filesystem::path>& dependencies = {});
} // namespace star::editor
