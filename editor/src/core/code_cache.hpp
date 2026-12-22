#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

#include "star/scripting/script_host.hpp"

namespace star::editor {
    [[nodiscard]] std::optional<scripting::CompiledCode> read_kept_code(const std::filesystem::path& folder,
                                                                        std::string_view key);

    void keep_code(const std::filesystem::path& folder, std::string_view key, const scripting::CompiledCode& game);
} // namespace star::editor
