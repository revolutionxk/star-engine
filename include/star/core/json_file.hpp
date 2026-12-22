#pragma once

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "star/core/file.hpp"
#include "star/core/result.hpp"

namespace star {
    enum class JsonError : u8 {
        Unreadable,
        Malformed
    };

    [[nodiscard]] inline std::string_view describe(const JsonError error) {
        return error == JsonError::Unreadable ? "the file cannot be opened" : "the file is not valid JSON";
    }

    [[nodiscard]] inline Result<nlohmann::json, JsonError> read_json(const std::filesystem::path& path) {
        const auto bytes = read_file(path);
        if (!bytes)
            return fail(JsonError::Unreadable, path.string());
        try {
            return nlohmann::json::parse(*bytes);
        } catch (const nlohmann::json::parse_error& error) {
            const auto end = bytes->begin() + static_cast<std::ptrdiff_t>(std::min(error.byte, bytes->size()));
            const auto line = 1 + std::count(bytes->begin(), end, '\n');
            return fail(JsonError::Malformed, path.string(), "line " + std::to_string(line));
        }
    }
} // namespace star
