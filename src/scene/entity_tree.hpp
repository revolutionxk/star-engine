#pragma once

#include <nlohmann/json.hpp>

#include "star/ecs/serialization.hpp"
#include "star/ecs/world.hpp"

namespace star::scene {
    class PrefabLibrary;

    struct TreeWriter {
        PrefabLibrary& prefabs;
        const resources::ResourceManager& resources;
        bool has_ids{false};
        bool has_added{true};

        [[nodiscard]] nlohmann::json entity(const ecs::Entity& entity) const;
        [[nodiscard]] nlohmann::json children(const ecs::Entity& parent) const;
        [[nodiscard]] nlohmann::json changes(const ecs::Entity& entity, const ecs::Entity& source) const;
        [[nodiscard]] nlohmann::json changes_of_root(const ecs::Entity& entity, const ecs::Entity& source) const;
    };

    struct TreeReader {
        PrefabLibrary& prefabs;
        ecs::World& world;
        ecs::ReadContext& context;

        ecs::Entity entity(const nlohmann::json& node, const ecs::Entity& parent) const;
        void children(const nlohmann::json& nodes, const ecs::Entity& parent) const;
        void changes(const nlohmann::json& changes, const ecs::Entity& entity) const;

      private:
        ecs::Entity instance(const nlohmann::json& node, const ecs::Entity& parent, const std::string& name) const;
    };

    [[nodiscard]] ecs::Entity part_of(const ecs::Entity& parent, u32 id);
} // namespace star::scene
