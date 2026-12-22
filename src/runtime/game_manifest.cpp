#include "star/runtime/game_manifest.hpp"

namespace star::runtime {
    nlohmann::json to_json(const GameManifest& manifest) {
        return {{"title", manifest.title},
                {"default_scene", manifest.default_scene},
                {"physics_rate", manifest.physics_rate}};
    }

    std::optional<GameManifest> read_manifest(const nlohmann::json& document) {
        const auto text = [&document](const char* key) {
            const auto it = document.find(key);
            return it != document.end() && it->is_string() ? it->get<std::string>() : std::string{};
        };

        GameManifest manifest{.title = text("title"), .default_scene = text("default_scene")};
        if (manifest.title.empty() || manifest.default_scene.empty())
            return std::nullopt;
        if (const auto rate = document.find("physics_rate"); rate != document.end() && rate->is_number_unsigned())
            manifest.physics_rate = physics::usable_step_rate(rate->get<u32>());
        return manifest;
    }
} // namespace star::runtime
