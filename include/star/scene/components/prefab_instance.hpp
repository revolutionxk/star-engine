#pragma once

#include <nlohmann/json.hpp>

#include "star/ecs/component_registry.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::components {
    struct PrefabInstance {
        resources::AssetId prefab;
        nlohmann::json lost;
    };

    struct PrefabPart {
        u32 id{0};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::PrefabInstance> {
        static constexpr std::string_view name = "PrefabInstance";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple();
    };

    template<>
    struct reflection::TypeInfo<components::PrefabPart> {
        static constexpr std::string_view name = "PrefabPart";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple();
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::PrefabInstance, star::ecs::RegistrationFlags::Internal);
STAR_REGISTER_COMPONENT(star::components::PrefabPart, star::ecs::RegistrationFlags::Internal);
