#include "star/resources/source/asset_id.hpp"

#include <nlohmann/json.hpp>

namespace star::resources {
    static std::string text_at(const nlohmann::json& j, const char* key) {
        const auto it = j.find(key);
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }

    bool is_builtin(const std::string& name) {
        return name.starts_with("__");
    }

    std::optional<std::string> moved_name(const std::string& name, const std::string& from, const std::string& to) {
        const bool is_inside = name.starts_with(from) &&
                               (name.size() == from.size() || name[from.size()] == '/' || name[from.size()] == '#');
        return is_inside && !from.empty() ? std::optional{to + name.substr(from.size())} : std::nullopt;
    }

    void to_json(nlohmann::json& j, const AssetId& id) {
        j = nlohmann::json::object();
        if (!id.name.empty())
            j["name"] = id.name;
        if (id.uuid.is_valid())
            j["uuid"] = id.uuid.to_string();
    }

    void from_json(const nlohmann::json& j, AssetId& id) {
        id.uuid = UUID::parse(text_at(j, "uuid")).value_or(UUID{});
        id.name = text_at(j, "name");
    }

    void to_json(nlohmann::json& j, const PrefabRef& ref) {
        j = {{"prefab", ref.prefab}};
    }

    void from_json(const nlohmann::json& j, PrefabRef& ref) {
        ref.prefab = j.value("prefab", AssetId{});
    }

    void to_json(nlohmann::json& j, const SoundRef& ref) {
        j = {{"sound", ref.sound}};
    }

    void from_json(const nlohmann::json& j, SoundRef& ref) {
        ref.sound = j.value("sound", AssetId{});
    }

    void to_json(nlohmann::json& j, const PrefabKey& key) {
        j = PrefabRef{{.uuid = key.uuid}};
    }

    void from_json(const nlohmann::json& j, PrefabKey& key) {
        key.uuid = j.get<PrefabRef>().prefab.uuid;
    }
} // namespace star::resources
