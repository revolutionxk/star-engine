#include "star/resources/source/asset_id.hpp"

#include <nlohmann/json.hpp>

namespace star::resources {
    bool is_builtin(const std::string& name) {
        return name.starts_with("__");
    }

    void write_asset_id(nlohmann::json& j, const std::string& key, const AssetId& id) {
        j[key] = id.name;
        if (id.uuid.is_valid())
            j[key + "Uuid"] = id.uuid.to_string();
    }

    AssetId read_asset_id(const nlohmann::json& j, const std::string& key) {
        return {UUID::parse(j.value(key + "Uuid", std::string{})).value_or(UUID{}), j.value(key, std::string{})};
    }
} // namespace star::resources
