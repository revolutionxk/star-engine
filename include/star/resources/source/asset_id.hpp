#pragma once

#include <string>

#include <nlohmann/json_fwd.hpp>

#include "star/core/uuid.hpp"

namespace star::resources {
    struct AssetId {
        UUID uuid{};
        std::string name{};
    };

    [[nodiscard]] bool is_builtin(const std::string& name);

    void write_asset_id(nlohmann::json& j, const std::string& key, const AssetId& id);
    [[nodiscard]] AssetId read_asset_id(const nlohmann::json& j, const std::string& key);
} // namespace star::resources
