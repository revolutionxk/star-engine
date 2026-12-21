#pragma once

#include <unordered_map>
#include <vector>

#include <flecs.h>

#include "commands/entity_commands.hpp"

namespace star::editor {
    class SceneSnapshot {
      public:
        explicit SceneSnapshot(const flecs::entity root) : m_root(root) {
            root.children([this](const flecs::entity child) { collect_subtree(child, m_entities); });
        }

        void restore() const {
            const auto world = m_root.world();
            clear(world);

            for (const auto& saved : m_entities)
                if (index_is_revivable(world, saved.id))
                    world.make_alive(saved.id);

            std::unordered_map<flecs::entity_t, flecs::entity_t> replaced;
            for (const auto& saved : m_entities)
                if (!world.is_alive(saved.id))
                    replaced[saved.id] = world.entity().id();

            const auto current_id = [&replaced](const flecs::entity_t id) {
                const auto it = replaced.find(id);
                return it != replaced.end() ? it->second : id;
            };
            for (const auto& saved : m_entities)
                apply_saved(world.entity(current_id(saved.id)), current_id(saved.parent), saved);
        }

      private:
        void clear(const flecs::world& world) const {
            std::vector<flecs::entity> current;
            m_root.children([&current](const flecs::entity child) { current.push_back(child); });
            for (const auto& saved : m_entities)
                current.push_back(world.entity(saved.id));

            for (const auto& entity : current)
                if (entity.is_alive())
                    entity.destruct();
        }

        flecs::entity m_root;
        std::vector<SavedEntity> m_entities;
    };
} // namespace star::editor
