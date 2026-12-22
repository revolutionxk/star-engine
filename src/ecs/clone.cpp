#include "star/ecs/clone.hpp"

#include <string>

#include "star/ecs/component_registry.hpp"
#include "star/ecs/components/camera.hpp"

namespace star::ecs {
    void copy_components(const Entity& from, const Entity& to) {
        const auto& registry = reflection::TypeRegistry::instance();
        for (const auto& type : registry.all_types()) {
            const auto* storage = registry.extension<EcsComponentInfo>(type.id);
            if (!storage || !storage->has(from) || type.id == reflection::id_of<components::PrimaryCamera>())
                continue;
            const void* data = storage->is_empty ? nullptr : storage->data(from);
            const auto saved = data ? type.clone(data) : std::any{};
            storage->add(to);
            if (saved.has_value())
                type.restore(storage->data(to), saved);
        }
    }

    Entity clone(World& world, const Entity& entity, const Entity& parent, const std::string& name) {
        const auto copy = world.create();
        copy.child_of(parent, name.empty() ? std::string{entity.name()} : name);
        copy_components(entity, copy);
        for (const auto& child : entity.children())
            clone(world, child, copy);
        return copy;
    }

    Entity clone(World& world, const Entity& entity) {
        return clone(world, entity, entity.parent());
    }
} // namespace star::ecs
