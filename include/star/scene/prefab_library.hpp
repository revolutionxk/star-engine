#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "star/core/result.hpp"
#include "star/ecs/world.hpp"
#include "star/resources/asset_error.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class PrefabLibrary {
      public:
        PrefabLibrary();

        PrefabLibrary(const PrefabLibrary&) = delete;
        PrefabLibrary& operator=(const PrefabLibrary&) = delete;

        void use(resources::ResourceManager& resources) noexcept {
            m_resources = &resources;
        }

        [[nodiscard]] Result<ecs::Entity, resources::AssetError> find(const resources::AssetId& prefab);
        [[nodiscard]] ecs::Entity source_of(const ecs::Entity& entity);
        [[nodiscard]] std::vector<std::string> opened() const;
        void clear();

        [[nodiscard]] ecs::World& world() noexcept {
            return m_world;
        }

      private:
        [[nodiscard]] Result<ecs::Entity, resources::AssetError> open(const std::string& name);

        ecs::World m_world;
        ecs::Entity m_root;
        resources::ResourceManager* m_resources{nullptr};
        std::map<std::string, ecs::Entity> m_sources;
        std::set<std::string> m_opening;
    };
} // namespace star::scene
