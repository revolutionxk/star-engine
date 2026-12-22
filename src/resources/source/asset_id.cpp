#include "star/resources/source/asset_id.hpp"

#include <nlohmann/json.hpp>

namespace star::resources {
    namespace detail {
        std::string text_at(const nlohmann::json& j, const char* key) {
            const auto it = j.find(key);
            return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
        }
    } // namespace detail

    bool is_builtin(const std::string& name) {
        return name.starts_with("__");
    }

    void to_json(nlohmann::json& j, const AssetId& id) {
        j = nlohmann::json::object();
        if (!id.name.empty())
            j["name"] = id.name;
        if (id.uuid.is_valid())
            j["uuid"] = id.uuid.to_string();
    }

    void from_json(const nlohmann::json& j, AssetId& id) {
        id.uuid = UUID::parse(detail::text_at(j, "uuid")).value_or(UUID{});
        id.name = detail::text_at(j, "name");
    }
} // namespace star::resources
