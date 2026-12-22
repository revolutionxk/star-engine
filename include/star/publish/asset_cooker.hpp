#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "star/core/result.hpp"
#include "star/project/project.hpp"
#include "star/scripting/script_host.hpp"

namespace star::publish {
    enum class CookError : u8 {
        SceneMissing,
        WriteFailed
    };

    [[nodiscard]] std::string_view describe(CookError error);

    struct CookReport {
        std::size_t asset_count{0};
        std::vector<std::string> missing;
    };

    using CookProgress = std::function<void(const std::string& asset)>;

    [[nodiscard]] Result<CookReport, CookError> cook_project(const project::Project& project,
                                                             const std::filesystem::path& pack_file,
                                                             const scripting::CompiledCode& code = {},
                                                             const CookProgress& progress = {});
} // namespace star::publish
