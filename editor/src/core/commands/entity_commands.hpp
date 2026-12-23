#pragma once

#include <algorithm>
#include <any>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "command.hpp"
#include "star/core/reflection/type_registry.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/dynamic_component.hpp"
#include "star/ecs/entity.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"

namespace star::editor {
    struct TagPresence {};

    inline std::string title_of(const std::vector<ecs::Entity>& entities) {
        return entities.size() == 1 ? std::string{entities.front().name()}
                                    : std::to_string(entities.size()) + " entities";
    }

    inline const reflection::RuntimeTypeInfo* runtime_type(const reflection::TypeId type) {
        return reflection::TypeRegistry::instance().find(type);
    }

    inline const ecs::EcsComponentInfo* component_info(const reflection::TypeId type) {
        return reflection::TypeRegistry::instance().extension<ecs::EcsComponentInfo>(type);
    }

    inline std::any clone_component(const ecs::Entity& entity, const reflection::TypeId type) {
        const auto* info = runtime_type(type);
        const auto* ecs_info = component_info(type);
        if (!info || !ecs_info || !ecs_info->has(entity))
            return {};
        if (ecs_info->is_empty)
            return TagPresence{};

        const void* data = ecs_info->data(entity);
        return data ? info->clone(data) : std::any{};
    }

    inline bool restore_component(const ecs::Entity& entity, const reflection::TypeId type, const std::any& boxed) {
        const auto* info = runtime_type(type);
        const auto* ecs_info = component_info(type);
        if (!info || !ecs_info || !boxed.has_value())
            return ecs::keep_as_unknown(entity, boxed);

        if (!ecs_info->has(entity))
            ecs_info->add(entity);
        if (ecs_info->is_empty)
            return true;

        void* data = ecs_info->data(entity);
        return data && info->restore(data, boxed);
    }

    class SetComponentCommand final : public Command {
      public:
        SetComponentCommand(const ecs::Entity& entity, const reflection::TypeId type, std::any before, std::any after,
                            std::string label)
            : Command(std::move(label)), m_entity(entity), m_type(type), m_before(std::move(before)),
              m_after(std::move(after)) {}

        void execute() override {
            restore_component(m_entity, m_type, m_after);
        }

        void undo() override {
            restore_component(m_entity, m_type, m_before);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_entity.is_valid() && component_info(m_type) != nullptr && m_before.has_value() &&
                   m_after.has_value();
        }

      private:
        ecs::Entity m_entity;
        reflection::TypeId m_type;
        std::any m_before;
        std::any m_after;
    };

    class AddComponentCommand final : public Command {
      public:
        AddComponentCommand(const ecs::Entity& entity, const reflection::TypeId type, std::string label)
            : Command(std::move(label)), m_entity(entity), m_type(type) {}

        void execute() override {
            if (const auto* info = component_info(m_type))
                info->add(m_entity);
        }

        void undo() override {
            if (const auto* info = component_info(m_type))
                info->remove(m_entity);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_entity.is_valid() && component_info(m_type) != nullptr;
        }

      private:
        ecs::Entity m_entity;
        reflection::TypeId m_type;
    };

    class RemoveComponentCommand final : public Command {
      public:
        RemoveComponentCommand(const ecs::Entity& entity, const reflection::TypeId type, std::string label)
            : Command(std::move(label)), m_entity(entity), m_type(type), m_saved(clone_component(entity, type)) {}

        void execute() override {
            if (const auto* info = component_info(m_type))
                info->remove(m_entity);
        }

        void undo() override {
            restore_component(m_entity, m_type, m_saved);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_entity.is_valid() && component_info(m_type) != nullptr && m_saved.has_value();
        }

      private:
        ecs::Entity m_entity;
        reflection::TypeId m_type;
        std::any m_saved;
    };

    struct SavedComponent {
        reflection::TypeId type;
        std::any value;
    };

    inline std::vector<SavedComponent> clone_all_components(const ecs::Entity& entity) {
        std::vector<SavedComponent> saved;
        for (const auto& type_info : reflection::TypeRegistry::instance().all_types())
            if (auto boxed = clone_component(entity, type_info.id); boxed.has_value())
                saved.push_back({type_info.id, std::move(boxed)});
        return saved;
    }

    struct SavedEntity {
        u64 id{0};
        std::string name;
        u64 parent{0};
        std::vector<SavedComponent> components;
    };

    inline void save_subtree(const ecs::Entity& entity, std::vector<SavedEntity>& out) {
        out.push_back({entity.id(), std::string{entity.name()}, entity.parent().id(), clone_all_components(entity)});
        for (const auto& child : entity.children())
            save_subtree(child, out);
    }

    inline void apply_saved(ecs::Entity entity, const ecs::Entity& parent, const SavedEntity& saved) {
        if (parent.is_valid())
            entity.child_of(parent);
        if (!saved.name.empty())
            entity.rename(saved.name);
        for (const auto& [type, value] : saved.components)
            restore_component(entity, type, value);
    }

    class SubtreeCommand : public Command {
      public:
        [[nodiscard]] bool is_valid() const override {
            for (const auto& saved : m_saved)
                if (!m_world.can_revive(saved.id))
                    return false;

            const u64 parent = m_saved.front().parent;
            return parent == 0 || m_world.entity(parent).is_valid();
        }

      protected:
        SubtreeCommand(ecs::World& world, const ecs::Entity& entity, std::string label)
            : Command(std::move(label)), m_world(world) {
            save_subtree(entity, m_saved);
        }

        void bring_back() {
            if (m_world.entity(m_saved.front().id).is_valid())
                return;
            for (const auto& saved : m_saved)
                if (m_world.can_revive(saved.id))
                    apply_saved(m_world.revive(saved.id), m_world.entity(saved.parent), saved);
        }

        void take_away() {
            if (const auto entity = m_world.entity(m_saved.front().id); entity.is_valid())
                entity.destroy();
        }

      private:
        ecs::World& m_world;
        std::vector<SavedEntity> m_saved;
    };

    class DestroyEntityCommand final : public SubtreeCommand {
      public:
        DestroyEntityCommand(ecs::World& world, const ecs::Entity& entity, std::string label)
            : SubtreeCommand(world, entity, std::move(label)) {}

        void execute() override {
            take_away();
        }

        void undo() override {
            bring_back();
        }
    };

    class AddEntityCommand final : public SubtreeCommand {
      public:
        AddEntityCommand(ecs::World& world, const ecs::Entity& entity, std::string label)
            : SubtreeCommand(world, entity, std::move(label)) {}

        void execute() override {
            bring_back();
        }

        void undo() override {
            take_away();
        }
    };

    class DuplicateEntityCommand final : public Command {
      public:
        DuplicateEntityCommand(ecs::World& world, const ecs::Entity& entity, std::string label)
            : Command(std::move(label)), m_world(world) {
            save_subtree(entity, m_saved);
            for (auto& [id, name, parent, components] : m_saved)
                std::erase_if(components, [](const SavedComponent& component) {
                    return component.type == reflection::id_of<components::PrimaryCamera>();
                });
            m_ids.resize(m_saved.size());
        }

        void execute() override {
            for (std::size_t i = 0; i < m_saved.size(); ++i) {
                const auto copy = m_world.can_revive(m_ids[i]) ? m_world.revive(m_ids[i]) : m_world.create();
                m_ids[i] = copy.id();
                apply_saved(copy, m_world.entity(parent_of(i)), m_saved[i]);
            }
        }

        void undo() override {
            if (const auto entity = created(); entity.is_valid())
                entity.destroy();
        }

        [[nodiscard]] ecs::Entity created() const {
            return m_world.entity(m_ids.front());
        }

        [[nodiscard]] bool is_valid() const override {
            const u64 parent = m_saved.front().parent;
            return parent == 0 || m_world.entity(parent).is_valid();
        }

      private:
        [[nodiscard]] u64 parent_of(const std::size_t index) const {
            const u64 parent = m_saved[index].parent;
            const auto original = std::ranges::find(m_saved, parent, &SavedEntity::id);
            return original != m_saved.end() ? m_ids[static_cast<std::size_t>(original - m_saved.begin())] : parent;
        }

        ecs::World& m_world;
        std::vector<SavedEntity> m_saved;
        std::vector<u64> m_ids;
    };

    class CreateEntityCommand final : public Command {
      public:
        CreateEntityCommand(ecs::World& world, std::string name, const ecs::Entity& parent, std::string label,
                            std::vector<SavedComponent> components = {})
            : Command(std::move(label)), m_world(world), m_base_name(std::move(name)), m_parent(parent.id()),
              m_components(std::move(components)) {}

        void execute() override {
            auto entity = m_world.can_revive(m_id) ? m_world.revive(m_id) : m_world.create();
            m_id = entity.id();

            if (const auto parent = m_world.entity(m_parent); parent.is_valid())
                entity.child_of(parent);
            if (!m_base_name.empty()) {
                const bool reuse = !m_name.empty() && !entity.is_name_taken(m_name);
                entity.rename(reuse ? m_name : m_base_name);
                m_name = std::string{entity.name()};
            }
            for (const auto& [type, value] : m_components)
                restore_component(entity, type, value);
        }

        void undo() override {
            if (const auto entity = created(); entity.is_valid())
                entity.destroy();
        }

        [[nodiscard]] ecs::Entity created() const {
            return m_world.entity(m_id);
        }

        [[nodiscard]] bool is_valid() const override {
            return (m_id == 0 || m_world.can_revive(m_id)) && (m_parent == 0 || m_world.entity(m_parent).is_valid());
        }

      private:
        ecs::World& m_world;
        std::string m_base_name;
        std::string m_name;
        u64 m_parent;
        u64 m_id{0};
        std::vector<SavedComponent> m_components;
    };

    class ReparentCommand final : public Command {
      public:
        ReparentCommand(const ecs::Entity& entity, const ecs::Entity& new_parent, std::string label)
            : Command(std::move(label)), m_entity(entity), m_old_parent(entity.parent()), m_new_parent(new_parent),
              m_name(entity.name()), m_transform(clone_component(entity, reflection::id_of<components::Transform>())) {}

        void execute() override {
            const auto world = ecs::world_matrix(m_entity);
            m_entity.child_of(m_new_parent, m_name);
            if (auto* transform = m_entity.get_mut<components::Transform>())
                *transform = ecs::local_transform(m_entity, world);
        }

        void undo() override {
            m_entity.child_of(m_old_parent, m_name);
            restore_component(m_entity, reflection::id_of<components::Transform>(), m_transform);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_entity.is_valid();
        }

      private:
        ecs::Entity m_entity;
        ecs::Entity m_old_parent;
        ecs::Entity m_new_parent;
        std::string m_name;
        std::any m_transform;
    };

    class RenameEntityCommand final : public Command {
      public:
        RenameEntityCommand(const ecs::Entity& entity, std::string new_name, std::string label)
            : Command(std::move(label)), m_entity(entity), m_old_name(entity.name()), m_new_name(std::move(new_name)) {}

        void execute() override {
            m_entity.rename(m_new_name);
        }

        void undo() override {
            m_entity.rename(m_old_name);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_entity.is_valid();
        }

      private:
        ecs::Entity m_entity;
        std::string m_old_name;
        std::string m_new_name;
    };
} // namespace star::editor
