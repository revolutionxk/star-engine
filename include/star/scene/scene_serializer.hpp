#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/ecs/entity.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;

    inline constexpr u32 SCENE_VERSION = 4;

    enum class SceneError : u8 {
        NotFound,
        Malformed,
        NewerVersion,
        WriteFailed
    };

    [[nodiscard]] std::string_view describe(SceneError error);

    struct SceneReport {
        std::vector<std::string> problems;
    };

    [[nodiscard]] Result<nlohmann::json, SceneError> upgrade_scene(nlohmann::json document);
    void upgrade_prefab(nlohmann::json& document);

    [[nodiscard]] nlohmann::json serialize_scene(const Scene& scene, const resources::ResourceManager& resources);
    [[nodiscard]] Result<SceneReport, SceneError> deserialize_scene(Scene& scene, nlohmann::json document,
                                                                    resources::ResourceManager& resources);

    [[nodiscard]] Result<SceneReport, SceneError>
    add_scene(Scene& scene, nlohmann::json document, const ecs::Entity& parent, resources::ResourceManager& resources);

    [[nodiscard]] Result<void, SceneError> save_scene(const Scene& scene, const std::filesystem::path& path,
                                                      const resources::ResourceManager& resources);
    [[nodiscard]] Result<nlohmann::json, SceneError> read_scene(const std::filesystem::path& path);
    [[nodiscard]] Result<nlohmann::json, SceneError> read_prefab(const std::filesystem::path& path);
    [[nodiscard]] Result<SceneReport, SceneError> load_scene(Scene& scene, const std::filesystem::path& path,
                                                             resources::ResourceManager& resources);
} // namespace star::scene
