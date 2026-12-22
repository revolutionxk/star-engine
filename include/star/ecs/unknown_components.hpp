#pragma once

#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "star/core/reflection/reflect.hpp"

namespace star::components {
    struct UnknownComponents {
        std::map<std::string, nlohmann::json> saved;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::UnknownComponents> {
        static constexpr std::string_view name = "UnknownComponents";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple();
    };
} // namespace star
