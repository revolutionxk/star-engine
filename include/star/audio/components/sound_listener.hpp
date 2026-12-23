#pragma once

#include "star/ecs/component_registry.hpp"

namespace star::components {
    struct SoundListener {
        bool turns_with_camera{true};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::SoundListener> {
        static constexpr std::string_view name = "SoundListener";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("turns_with_camera", "Turns with camera", &components::SoundListener::turns_with_camera) |
            attr::Tooltip{"Left and right match the screen, even when the entity looks somewhere else"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::SoundListener);
