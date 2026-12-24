#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "star/publish/game_exporter.hpp"

namespace star::publish {
    struct AndroidPackage {
        std::string title;
        std::string id;
        std::filesystem::path players;
        std::filesystem::path pack;
        std::filesystem::path parts;
        std::filesystem::path target;
        bool has_scripts{false};
    };

    [[nodiscard]] std::string android_id(const std::string& id);
    [[nodiscard]] std::vector<std::filesystem::path> android_players(const std::filesystem::path& folder);
    [[nodiscard]] Result<void, ExportError> write_android_package(const AndroidPackage& package);
} // namespace star::publish
