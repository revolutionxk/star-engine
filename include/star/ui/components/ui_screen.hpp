#pragma once

#include <string>

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"

namespace star::components {
    struct UiScreen {
        std::string document{"Assets/UI/Hud.rml"};
        bool visible{true};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::UiScreen> {
        static constexpr std::string_view name = "UiScreen";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(field("document", "Document", &components::UiScreen::document) |
                                                           attr::Tooltip{"An .rml file inside Assets/UI"},
                                                       field("visible", "Visible", &components::UiScreen::visible));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::UiScreen);
