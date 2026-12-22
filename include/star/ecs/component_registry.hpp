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
        Internal = 1 << 2,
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
        std::function<flecs::entity_t(flecs::world&)> id_in;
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
        info.id_in = [](flecs::world& w) { return w.component<T>().id(); };

        reflection::TypeRegistry::instance().extend<EcsComponentInfo>(reflection::id_of<T>(), std::move(info));
    }

    [[nodiscard]] nlohmann::json serialize_components(const Entity& entity, const WriteContext& context);
    void deserialize_components(const Entity& entity, const nlohmann::json& components, ReadContext& context);
    void register_world_components(flecs::world& world);
} // namespace star::ecs

#define STAR_REGISTER_COMPONENT(T, ...)                                                                                \
    namespace star::ecs {                                                                                              \
        [[maybe_unused]] static const bool STAR_META_CONCAT(_registered_, __COUNTER__) = [] {                          \
            register_component<T>(__VA_ARGS__);                                                                        \
            return true;                                                                                               \
        }();                                                                                                           \
    }
