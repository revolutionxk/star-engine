#pragma once

#include <string>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"

namespace star::resources {
    struct AnimationGraph;
    struct Rig;
} // namespace star::resources

namespace star::components {
    struct Animator {
        Handle<resources::Rig> rig{};
        Handle<resources::AnimationGraph> graph{};
        std::string clip;
        f32 speed{1.0f};
        f32 time{0.0f};
        f32 fade{0.2f};
        bool loops{true};
        bool is_playing{true};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Animator> {
        static constexpr std::string_view name = "Animator";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("clip", "Clip", &components::Animator::clip) | attr::Tooltip{"The animation of the model to play"},
            field("speed", "Speed", &components::Animator::speed) | attr::Range{-4.0f, 4.0f},
            field("time", "Time", &components::Animator::time) | attr::Range{0.0f, 600.0f} |
                attr::Tooltip{"Seconds into the clip"},
            field("fade", "Fade", &components::Animator::fade) | attr::Range{0.0f, 5.0f} |
                attr::Tooltip{"Seconds it takes to change from one clip to the next"},
            field("loops", "Loop", &components::Animator::loops),
            field("is_playing", "Playing", &components::Animator::is_playing));
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const Animator& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, Animator& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::Animator);
