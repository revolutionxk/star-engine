#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace star::editor {
    [[nodiscard]] inline std::string asset_label(const std::string& name) {
        constexpr std::string_view BUILT_IN = "__default_";
        return name.starts_with(BUILT_IN) ? name.substr(BUILT_IN.size())
                                          : std::filesystem::path{name}.filename().string();
    }
} // namespace star::editor
