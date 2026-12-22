#pragma once

#include <any>
#include <functional>
#include <optional>
#include <string>
#include <typeindex>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/core/reflection/type_registry.hpp"
#include "star/ecs/serialization.hpp"
#include "star/ecs/world.hpp"

namespace star::ecs {
    struct ValueType {
        std::type_index type;
        std::size_t size;
        std::size_t alignment;
        void (*construct)(void* place);
        void (*destroy)(void* place);
        void (*copy)(void* to, const void* from);
        bool (*is_same)(const void* a, const void* b);
        nlohmann::json (*write)(const void* place);
        void (*read)(const nlohmann::json& json, void* place);

        template<typename T>
        [[nodiscard]] static const ValueType& of() {
            static const ValueType type{
                .type = typeid(T),
                .size = sizeof(T),
                .alignment = alignof(T),
                .construct = [](void* place) { new (place) T{}; },
                .destroy = [](void* place) { static_cast<T*>(place)->~T(); },
                .copy = [](void* to, const void* from) { *static_cast<T*>(to) = *static_cast<const T*>(from); },
                .is_same = [](const void* a,
                              const void* b) { return *static_cast<const T*>(a) == *static_cast<const T*>(b); },
                .write = [](const void* place) { return nlohmann::json(*static_cast<const T*>(place)); },
                .read = [](const nlohmann::json& json, void* place) { json.get_to(*static_cast<T*>(place)); },
            };
            return type;
        }
    };

    struct DynamicField {
        std::string key;
        std::string label;
        const ValueType* type{nullptr};
        nlohmann::json initial;
        std::vector<reflection::AnyAttr> attributes;
        std::vector<std::string> options;
        std::size_t offset{0};
        bool is_saved{true};
    };

    struct PlainMemory {
        std::vector<u8> initial;
        std::size_t alignment{1};
    };

    struct DynamicComponent {
        std::string name;
        std::vector<DynamicField> fields;
        std::optional<PlainMemory> memory;
    };

    struct DynamicValues {
        std::string type;
        nlohmann::json values;
    };

    using ComponentLifecycle = std::function<void(const Entity& entity, reflection::TypeId type)>;

    struct DynamicEvents {
        ComponentLifecycle on_add;
        ComponentLifecycle on_remove;
    };

    void register_dynamic_component(const DynamicComponent& component, DynamicEvents events = {});
    void unregister_dynamic_component(reflection::TypeId type);

    void keep_as_unknown(World& world, reflection::TypeId type);
    bool keep_as_unknown(const Entity& entity, const std::any& saved);
    void bring_back_known(World& world, ReadContext& context);
} // namespace star::ecs
