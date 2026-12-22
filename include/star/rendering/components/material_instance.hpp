#pragma once
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/rendering/material_property.hpp"

namespace star::resources {
    struct Material;
} // namespace star::resources

namespace star::components {
    struct MaterialInstance {
        Handle<resources::Material> material{};
        std::vector<rendering::MaterialProperty> parameters;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::MaterialInstance> {
        static constexpr std::string_view name = "MaterialInstance";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple();
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const MaterialInstance& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, MaterialInstance& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::MaterialInstance);
