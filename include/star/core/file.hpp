#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "star/core/types.hpp"

namespace star {
    struct FilePart {
        std::filesystem::path path;
        u64 offset{0};
        std::optional<u64> size;

        FilePart(std::filesystem::path whole) : path(std::move(whole)) {}

        FilePart(std::filesystem::path file, const u64 from, const u64 length)
            : path(std::move(file)), offset(from), size(length) {}
    };

    [[nodiscard]] std::optional<std::vector<u8>> read_file(const std::filesystem::path& path);
    [[nodiscard]] std::optional<std::vector<u8>> read_file(const FilePart& part);

    [[nodiscard]] std::error_code write_file(const std::filesystem::path& path, std::string_view contents);
} // namespace star
