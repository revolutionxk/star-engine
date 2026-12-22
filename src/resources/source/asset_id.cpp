#include "star/resources/source/asset_id.hpp"

#include <nlohmann/json.hpp>

namespace star::resources {
    namespace detail {
        std::string text_at(const nlohmann::json& j, const std::string& key) {
            const auto it = j.find(key);
            return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
        }
    } // namespace detail

    bool is_builtin(const std::string& name) {
        return name.starts_with("__");
    }

    void write_asset_id(nlohmann::json& j, const std::string& key, const AssetId& id) {
        j[key] = id.name;
        if (id.uuid.is_valid())
            j[key + "Uuid"] = id.uuid.to_string();
    }

    AssetId read_asset_id(const nlohmann::json& j, const std::string& key) {
        return {UUID::parse(detail::text_at(j, key + "Uuid")).value_or(UUID{}), detail::text_at(j, key)};
    }
} // namespace star::resources
