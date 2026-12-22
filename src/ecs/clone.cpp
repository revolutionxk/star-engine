#include "star/ecs/clone.hpp"

#include <string>

#include "star/ecs/component_registry.hpp"
#include "star/ecs/components/camera.hpp"

namespace star::ecs {
    static void copy_components(const Entity& from, const Entity& to) {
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

    static Entity clone_under(World& world, const Entity& entity, const Entity& parent) {
        const auto copy = world.create();
        copy.child_of(parent, std::string{entity.name()});
        copy_components(entity, copy);
        for (const auto& child : entity.children())
            clone_under(world, child, copy);
        return copy;
    }

    Entity clone(World& world, const Entity& entity) {
        return clone_under(world, entity, entity.parent());
    }
} // namespace star::ecs
