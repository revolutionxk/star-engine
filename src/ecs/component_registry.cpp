#include "star/ecs/component_registry.hpp"

#include "star/ecs/unknown_components.hpp"

STAR_REGISTER_COMPONENT(star::components::UnknownComponents, star::ecs::RegistrationFlags::Internal);

namespace star::ecs {
    using components::UnknownComponents;

    static const EcsComponentInfo* info_of(const std::string_view name) {
        const auto& registry = reflection::TypeRegistry::instance();
        const auto* type = registry.find(name);
        return type ? registry.extension<EcsComponentInfo>(type->id) : nullptr;
    }

    nlohmann::json serialize_components(const Entity& entity, const WriteContext& context) {
        const auto& registry = reflection::TypeRegistry::instance();
        nlohmann::json j = nlohmann::json::object();
        if (const auto* unknown = entity.get<UnknownComponents>())
            for (const auto& [name, saved] : unknown->saved)
                j[name] = saved;
        for (const auto& type : registry.all_types()) {
            const auto* ecs = registry.extension<EcsComponentInfo>(type.id);
            if (ecs && !has_flag(ecs->flags, RegistrationFlags::Internal) && ecs->has(entity))
                j[std::string{type.name}] = ecs->serialize(entity, context);
        }
        return j;
    }

    void deserialize_components(const Entity& entity, const nlohmann::json& components, ReadContext& context) {
        const std::string owner = context.place;
        for (const auto& [name, fields] : components.items()) {
            context.place = owner.empty() ? name : owner + "/" + name;

            const auto* ecs = info_of(name);
            if (!ecs) {
                if (!entity.has<UnknownComponents>())
                    entity.add<UnknownComponents>();
                entity.get_mut<UnknownComponents>()->saved[name] = fields;
                context.report("this component does not exist now. Its values were kept");
                continue;
            }

            try {
                ecs->deserialize(entity, fields, context);
            } catch (const nlohmann::json::exception& error) {
                context.report(error.what());
            }
        }
        context.place = owner;
    }

    void register_world_components(flecs::world& world) {
        const auto& registry = reflection::TypeRegistry::instance();
        for (const auto& type : registry.all_types())
            if (const auto* ecs = registry.extension<EcsComponentInfo>(type.id))
                ecs->register_world(world, type.name);
    }
} // namespace star::ecs
