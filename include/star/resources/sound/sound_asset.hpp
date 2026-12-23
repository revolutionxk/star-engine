#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/resources/sound/sound.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::resources {
    class ResourceManager;

    [[nodiscard]] std::optional<AssetId> find_sound(const std::string& name, const ResourceManager& resources);
    [[nodiscard]] std::vector<AssetId> sound_clips(const nlohmann::json& document);
    [[nodiscard]] nlohmann::json sound_to_json(const Sound& sound, const ResourceManager& resources);
    [[nodiscard]] Sound sound_from_json(const nlohmann::json& document, ResourceManager& resources,
                                        std::vector<std::string>& problems);
} // namespace star::resources
