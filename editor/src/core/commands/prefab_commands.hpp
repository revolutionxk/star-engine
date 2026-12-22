#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "entity_commands.hpp"
#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    class ReplaceSubtreeCommand final : public Command {
      public:
        ReplaceSubtreeCommand(ecs::World& world, std::vector<SavedEntity> before, std::string label)
            : Command(std::move(label)), m_world(world), m_before(std::move(before)) {
            save_subtree(world.entity(m_before.front().id), m_after);
        }

        void execute() override {
            put_back(m_after);
        }

        void undo() override {
            put_back(m_before);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_world.entity(m_before.front().id).is_valid();
        }

      private:
        static void remove_others(const ecs::Entity& entity, const std::unordered_set<u64>& wanted) {
            for (const auto& child : entity.children())
                if (wanted.contains(child.id()))
                    remove_others(child, wanted);
                else
                    child.destroy();
        }

        static void set_components(const ecs::Entity& entity, const std::vector<SavedComponent>& components) {
            for (const auto& type : reflection::TypeRegistry::instance().all_types())
                if (const auto* info = component_info(type.id);
                    info && info->has(entity) && !std::ranges::contains(components, type.id, &SavedComponent::type))
                    info->remove(entity);
            for (const auto& [type, value] : components)
                restore_component(entity, type, value);
        }

        void change_id(const u64 old, const u64 id) {
            for (auto* saved : {&m_before, &m_after})
                for (auto& entity : *saved) {
                    if (entity.id == old)
                        entity.id = id;
                    if (entity.parent == old)
                        entity.parent = id;
                }
        }

        void put_back(const std::vector<SavedEntity>& saved) {
            std::unordered_set<u64> wanted;
            for (const auto& entity : saved)
                wanted.insert(entity.id);
            remove_others(m_world.entity(saved.front().id), wanted);
            for (const auto& entity : saved)
                if (m_world.can_revive(entity.id))
                    m_world.revive(entity.id);
            for (const u64 id : wanted)
                if (!m_world.entity(id).is_valid())
                    change_id(id, m_world.create().id());

            for (const auto& [id, name, parent, components] : saved) {
                const auto entity = m_world.entity(id);
                if (entity.parent().id() != parent)
                    entity.child_of(m_world.entity(parent), name);
                else if (entity.name() != name)
                    entity.rename(name);
                set_components(entity, components);
            }
        }

        ecs::World& m_world;
        std::vector<SavedEntity> m_before;
        std::vector<SavedEntity> m_after;
    };

    class WritePrefabCommand final : public Command {
      public:
        WritePrefabCommand(scene::Scene& scene, resources::ResourceManager& resources, std::filesystem::path file,
                           std::string before, std::string after, std::string label)
            : Command(std::move(label)), m_scene(scene), m_resources(resources), m_file(std::move(file)),
              m_before(std::move(before)), m_after(std::move(after)) {}

        void execute() override {
            write(m_after);
        }

        void undo() override {
            write(m_before);
        }

        [[nodiscard]] bool is_valid() const override {
            return true;
        }

      private:
        void write(const std::string& text) const {
            if (const auto error = write_file(m_file, text)) {
                STAR_LOG_ERROR(LogCategory::Editor, "'{}' was not saved. {}", m_file.string(), error.message());
                return;
            }
            scene::refresh_instances(m_scene, m_resources);
        }

        scene::Scene& m_scene;
        resources::ResourceManager& m_resources;
        std::filesystem::path m_file;
        std::string m_before;
        std::string m_after;
    };
} // namespace star::editor
