#pragma once

#include <unordered_map>
#include <vector>

#include "commands/entity_commands.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    class SceneSnapshot {
      public:
        explicit SceneSnapshot(scene::Scene& scene) : m_scene(scene) {
            for (const auto& child : scene.root().children())
                save_subtree(child, m_entities);
        }

        void restore() const {
            clear();

            auto& world = m_scene.world();
            for (const auto& saved : m_entities)
                if (world.can_revive(saved.id))
                    world.revive(saved.id);

            std::unordered_map<u64, u64> replaced;
            for (const auto& saved : m_entities)
                if (!world.entity(saved.id).is_valid())
                    replaced[saved.id] = world.create().id();

            const auto current = [&](const u64 id) {
                const auto it = replaced.find(id);
                return world.entity(it != replaced.end() ? it->second : id);
            };
            for (const auto& saved : m_entities)
                apply_saved(current(saved.id), current(saved.parent), saved);
        }

      private:
        void clear() const {
            auto entities = m_scene.root().children();
            for (const auto& saved : m_entities)
                entities.push_back(m_scene.world().entity(saved.id));
            for (const auto& entity : entities)
                if (entity.is_valid())
                    entity.destroy();
        }

        scene::Scene& m_scene;
        std::vector<SavedEntity> m_entities;
    };
} // namespace star::editor
