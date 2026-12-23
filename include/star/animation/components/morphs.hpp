#pragma once

#include <map>
#include <string>

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"

namespace star::components {
    struct Morphs {
        std::map<std::string, f32, std::less<>> weights;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Morphs> {
        static constexpr std::string_view name = "Morphs";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple();
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const Morphs& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, Morphs& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::Morphs);
