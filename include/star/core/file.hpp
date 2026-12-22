#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <system_error>
#include <vector>

#include "star/core/types.hpp"

namespace star {
    [[nodiscard]] std::optional<std::vector<u8>> read_file(const std::filesystem::path& path);

    [[nodiscard]] std::error_code write_file(const std::filesystem::path& path, std::string_view contents);
} // namespace star
