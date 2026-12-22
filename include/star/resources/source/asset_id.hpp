#pragma once

#include <string>

#include <nlohmann/json_fwd.hpp>

#include "star/core/uuid.hpp"

namespace star::resources {
    struct AssetId {
        UUID uuid{};
        std::string name{};

        [[nodiscard]] bool is_empty() const noexcept {
            return !uuid.is_valid() && name.empty();
        }
    };

    [[nodiscard]] bool is_builtin(const std::string& name);

    void to_json(nlohmann::json& j, const AssetId& id);
    void from_json(const nlohmann::json& j, AssetId& id);
} // namespace star::resources
