#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "star/project/game_settings.hpp"

namespace star::runtime {
    inline constexpr const char* PACK_FILE = "game.starpak";
    inline constexpr const char* MANIFEST_NAME = "game";
    inline constexpr const char* MANIFEST_FILE = "game.json";
    inline constexpr const char* CODE_FILE = "game.dll";
    inline constexpr const char* SYMBOLS_FILE = "game.pdb";

    struct GameManifest {
        std::string title;
        std::string default_scene;
        project::GameSettings settings;
    };

    [[nodiscard]] nlohmann::json to_json(const GameManifest& manifest);
    [[nodiscard]] std::optional<GameManifest> read_manifest(const nlohmann::json& document);
} // namespace star::runtime
