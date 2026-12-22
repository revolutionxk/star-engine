#pragma once

#include <functional>

#include <flecs.h>

#include <nlohmann/json.hpp>

#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"
#include "star/ecs/entity.hpp"
#include "star/ecs/serialization.hpp"

namespace star::ecs {
    enum class RegistrationFlags : u32 {
        None = 0,
        Required = 1 << 0,
        Hidden = 1 << 1,
    };

    constexpr RegistrationFlags operator|(RegistrationFlags a, RegistrationFlags b) {
        return static_cast<RegistrationFlags>(static_cast<u32>(a) | static_cast<u32>(b));
    }

    constexpr bool has_flag(RegistrationFlags flags, RegistrationFlags flag) {
        return (static_cast<u32>(flags) & static_cast<u32>(flag)) != 0;
    }

    struct EcsComponentInfo {
        RegistrationFlags flags{RegistrationFlags::None};
        bool is_empty{false};

        std::function<bool(const Entity&)> has;
        std::function<void(const Entity&)> add;
        std::function<void(const Entity&)> remove;
        std::function<void*(const Entity&)> data;
        std::function<nlohmann::json(const Entity&, const WriteContext&)> serialize;
        std::function<void(const Entity&, const nlohmann::json&, ReadContext&)> deserialize;
        std::function<void(flecs::world&, std::string_view)> register_world;
    };

    template<reflection::EcsComponent T>
    void register_component(RegistrationFlags flags = RegistrationFlags::None) {
        if constexpr (requires { requires reflection::TypeInfo<T>::required; })
            if (flags == RegistrationFlags::None)
                flags = RegistrationFlags::Required;

        reflection::TypeRegistry::instance().register_type<T>();

        EcsComponentInfo info;
        info.flags = flags;
        info.is_empty = std::is_empty_v<T>;
        info.has = [](const Entity& e) { return e.has<T>(); };
        info.add = [](const Entity& e) { Entity{e}.add<T>(); };
        info.remove = [](const Entity& e) { Entity{e}.remove<T>(); };
        info.data = [](const Entity& e) -> void* {
            if constexpr (std::is_empty_v<T>)
                return nullptr;
            else
                return e.get_mut<T>();
        };
        info.serialize = [](const Entity& e, const WriteContext& context) -> nlohmann::json {
            if constexpr (std::is_empty_v<T>) {
                return nlohmann::json::object();
            } else {
                if (const auto* c = e.get<T>())
                    return to_json(*c, context);
                return nullptr;
            }
        };
        info.deserialize = [](const Entity& e, const nlohmann::json& j, ReadContext& context) {
            if (!e.has<T>())
                Entity{e}.add<T>();
            if constexpr (!std::is_empty_v<T>)
                from_json(j, *e.get_mut<T>(), context);
        };
        info.register_world = [](flecs::world& w, std::string_view name) { w.component<T>(name.data()); };

        reflection::TypeRegistry::instance().extend<EcsComponentInfo>(typeid(T), std::move(info));
    }

    [[nodiscard]] inline nlohmann::json serialize_components(const Entity& entity, const WriteContext& context) {
        const auto& registry = reflection::TypeRegistry::instance();
        nlohmann::json j = nlohmann::json::object();
        for (const auto& type : registry.all_types()) {
            const auto* ecs = registry.extension<EcsComponentInfo>(type.type);
            if (ecs && ecs->has(entity))
                j[std::string{type.name}] = ecs->serialize(entity, context);
        }
        return j;
    }

    inline void deserialize_components(const Entity& entity, const nlohmann::json& components, ReadContext& context) {
        const auto& registry = reflection::TypeRegistry::instance();
        const std::string owner = context.place;
        for (const auto& [name, fields] : components.items()) {
            context.place = owner.empty() ? name : owner + "/" + name;

            const auto* type = registry.find(name);
            const auto* ecs = type ? registry.extension<EcsComponentInfo>(type->type) : nullptr;
            if (!ecs) {
                context.report("this component does not exist and was left out");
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

    inline void register_world_components(flecs::world& world) {
        for (const auto& type_info : reflection::TypeRegistry::instance().all_types()) {
            const auto* ecs = reflection::TypeRegistry::instance().extension<EcsComponentInfo>(type_info.type);
            if (!ecs)
                continue;
            ecs->register_world(world, type_info.name);
        }
    }
} // namespace star::ecs

#define STAR_REGISTER_COMPONENT(T, ...)                                                                                \
    namespace star::ecs {                                                                                              \
        [[maybe_unused]] static const bool STAR_META_CONCAT(_registered_, __COUNTER__) = [] {                          \
            register_component<T>(__VA_ARGS__);                                                                        \
            return true;                                                                                               \
        }();                                                                                                           \
    }
