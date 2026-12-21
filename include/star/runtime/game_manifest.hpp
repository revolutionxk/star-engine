#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

namespace star::runtime {
    inline constexpr const char* PACK_FILE = "game.starpak";
    inline constexpr const char* MANIFEST_NAME = "game";

    struct GameManifest {
        std::string title;
        std::string default_scene;
    };

    [[nodiscard]] nlohmann::json to_json(const GameManifest& manifest);
    [[nodiscard]] std::optional<GameManifest> read_manifest(const nlohmann::json& document);
} // namespace star::runtime
