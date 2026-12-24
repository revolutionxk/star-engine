#pragma once

#include <optional>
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

        [[nodiscard]] bool operator==(const AssetId& other) const noexcept {
            return uuid.is_valid() && other.uuid.is_valid() ? uuid == other.uuid : name == other.name;
        }
    };

    struct PrefabRef {
        AssetId prefab;

        [[nodiscard]] bool operator==(const PrefabRef&) const = default;
    };

    struct SoundRef {
        AssetId sound;

        [[nodiscard]] bool operator==(const SoundRef&) const = default;
    };

    struct PrefabKey {
        UUID uuid;

        [[nodiscard]] bool operator==(const PrefabKey&) const = default;
    };

    [[nodiscard]] bool is_builtin(const std::string& name);
    [[nodiscard]] std::optional<std::string> moved_name(const std::string& name, const std::string& from,
                                                        const std::string& to);

    void to_json(nlohmann::json& j, const AssetId& id);
    void from_json(const nlohmann::json& j, AssetId& id);
    void to_json(nlohmann::json& j, const PrefabRef& ref);
    void from_json(const nlohmann::json& j, PrefabRef& ref);
    void to_json(nlohmann::json& j, const SoundRef& ref);
    void from_json(const nlohmann::json& j, SoundRef& ref);
    void to_json(nlohmann::json& j, const PrefabKey& key);
    void from_json(const nlohmann::json& j, PrefabKey& key);
} // namespace star::resources
