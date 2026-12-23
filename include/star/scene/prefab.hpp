#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "star/core/result.hpp"
#include "star/ecs/entity.hpp"
#include "star/resources/asset_error.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;

    inline constexpr u32 PREFAB_VERSION = 2;

    [[nodiscard]] Result<ecs::Entity, resources::AssetError> spawn_prefab(Scene& scene,
                                                                          const resources::AssetId& prefab,
                                                                          const ecs::Entity& parent,
                                                                          const std::string& name = {});

    [[nodiscard]] ecs::Entity instance_of(const ecs::Entity& entity);
    [[nodiscard]] bool has_changes(const Scene& scene, const ecs::Entity& instance,
                                   const resources::ResourceManager& resources);

    void name_parts(const ecs::Entity& root);
    [[nodiscard]] nlohmann::json write_new_prefab(const Scene& scene, const ecs::Entity& root,
                                                  const resources::ResourceManager& resources);
    [[nodiscard]] nlohmann::json write_changed_prefab(const Scene& scene, const ecs::Entity& instance,
                                                      const resources::ResourceManager& resources);

    void revert_instance(Scene& scene, const ecs::Entity& instance, resources::ResourceManager& resources);
    void unpack_instance(const ecs::Entity& instance);
    void refresh_instances(Scene& scene, resources::ResourceManager& resources);
} // namespace star::scene
