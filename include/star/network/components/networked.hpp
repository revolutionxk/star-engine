#pragma once

#include "star/ecs/component_registry.hpp"

namespace star::components {
    struct Networked {
        bool sends_place{true};
        bool stays{false};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Networked> {
        using Networked = components::Networked;
        static constexpr std::string_view name = "Networked";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("sends_place", "Sends its place", &Networked::sends_place) |
                attr::Tooltip{"Where it is and which way it faces go from its owner to every player"},
            field("stays", "Stays", &Networked::stays) |
                attr::Tooltip{"When its owner leaves the game the host gets it. Without this it goes away"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Networked);
