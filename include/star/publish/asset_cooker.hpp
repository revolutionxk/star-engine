#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "star/project/project.hpp"

namespace star::publish {
    enum class CookError {
        SceneMissing,
        WriteFailed
    };

    struct CookReport {
        std::size_t asset_count{0};
        std::vector<std::string> missing;
    };

    using CookProgress = std::function<void(const std::string& asset)>;

    [[nodiscard]] std::expected<CookReport, CookError> cook_project(const project::Project& project,
                                                                    const std::filesystem::path& pack_file,
                                                                    const CookProgress& progress = {});
} // namespace star::publish
