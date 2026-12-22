#include "carried.hpp"

#include <utility>
#include <vector>

#include "commands/entity_commands.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"

namespace star::editor {
    CarriedEntity::CarriedEntity(ecs::World& world, const resources::ResourceManager& resources, Spawn spawn)
        : m_world(world), m_resources(resources), m_spawn(std::move(spawn)) {}

    CarriedEntity::~CarriedEntity() {
        leave();
    }

    void CarriedEntity::hover(const Spot& spot) {
        m_spot = spot;
        if (!m_entity.is_valid()) {
            const auto spawned = m_spawn();
            m_is_ready = spawned.has_value();
            m_entity = spawned.value_or(ecs::Entity{});
        }
        auto* transform = m_entity.is_valid() ? m_entity.get_mut<components::Transform>() : nullptr;
        if (!transform)
            return;
        transform->position = {};
        transform->position = resting_place(spot.surface, bounds_of(m_entity, m_resources), spot.step);
    }

    void CarriedEntity::leave() {
        if (m_entity.is_valid())
            m_entity.destroy();
        m_entity = {};
    }

    std::optional<ecs::Entity> CarriedEntity::drop(CommandStack& commands) {
        if (!m_entity.is_valid())
            hover(m_spot);
        if (!m_is_ready)
            return std::nullopt;
        const auto dropped = std::exchange(m_entity, {});
        if (dropped.is_valid())
            commands.push(std::make_unique<AddEntityCommand>(m_world, dropped, "Add " + std::string{dropped.name()}));
        return dropped;
    }

    std::string CarriedEntity::hint() const {
        return m_is_ready ? "" : "Loading...";
    }

    CarriedMaterial::~CarriedMaterial() {
        leave();
    }

    void CarriedMaterial::hover(const Spot& spot) {
        const auto& entity = spot.surface.entity;
        const auto wearer = entity.is_valid() && entity.has<components::MeshRenderer>() ? entity : ecs::Entity{};
        if (wearer == m_wearer)
            return;
        leave();
        if (!wearer.is_valid())
            return;
        m_wearer = wearer;
        m_fitting = wear_material(wearer, m_material);
        m_fitting->execute();
    }

    void CarriedMaterial::leave() {
        if (m_fitting && m_fitting->is_valid())
            m_fitting->undo();
        m_fitting.reset();
        m_wearer = {};
    }

    std::optional<ecs::Entity> CarriedMaterial::drop(CommandStack& commands) {
        const auto wearer = std::exchange(m_wearer, {});
        if (auto fitting = std::move(m_fitting)) {
            fitting->undo();
            commands.push(std::move(fitting));
        }
        return wearer;
    }

    std::string CarriedMaterial::hint() const {
        return m_wearer.is_valid() ? "Apply to " + std::string{m_wearer.name()} : "Drop on an object";
    }

    std::unique_ptr<Command> wear_material(const ecs::Entity& entity, const Handle<resources::Material> material) {
        std::vector<std::unique_ptr<Command>> steps;
        const auto& before = *entity.get<components::MeshRenderer>();
        auto after = before;
        after.material = material;
        steps.push_back(std::make_unique<SetComponentCommand>(entity, typeid(components::MeshRenderer), before,
                                                              std::move(after), ""));
        if (const auto* own = entity.get<components::MaterialInstance>())
            steps.push_back(std::make_unique<SetComponentCommand>(entity, typeid(components::MaterialInstance), *own,
                                                                  components::MaterialInstance{}, ""));
        return std::make_unique<GroupCommand>(std::move(steps), "Material of " + std::string{entity.name()});
    }
} // namespace star::editor
