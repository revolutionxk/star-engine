#pragma once

#include <string>

#include "star/ecs/component_registry.hpp"

namespace star::components {
    struct Attachment {
        std::string joint;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Attachment> {
        static constexpr std::string_view name = "Attachment";
        static constexpr bool is_component = true;
        static constexpr auto fields =
            std::make_tuple(field("joint", "Joint", &components::Attachment::joint) |
                            attr::Tooltip{"The joint of the animated model above to follow"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Attachment);
