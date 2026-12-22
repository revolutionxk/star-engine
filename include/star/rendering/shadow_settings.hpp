#pragma once

#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"

namespace star::rendering {
    inline constexpr u32 MAX_SHADOW_CASCADES = 4;

    struct ShadowSettings {
        bool enabled = true;
        f32 depth_bias = 0.05f;
        f32 normal_bias = 1.5f;
        f32 max_distance = 120.0f;
        f32 split_lambda = 0.85f;
        u32 cascade_count = 3;
        bool visualize_cascades = false;
    };
} // namespace star::rendering

namespace star {
    template<>
    struct reflection::TypeInfo<rendering::ShadowSettings> {
        static constexpr std::string_view name = "ShadowSettings";
        static constexpr auto fields = std::make_tuple(
            field("enabled", "Sun shadows", &rendering::ShadowSettings::enabled) | attr::Group{"Shadows"},
            field("depth_bias", "Depth bias", &rendering::ShadowSettings::depth_bias) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.001f} | attr::Range{0.0f, 0.5f} |
                attr::Tooltip{"Raise it if stripes appear, lower it if shadows detach"},
            field("normal_bias", "Normal bias", &rendering::ShadowSettings::normal_bias) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.01f} | attr::Range{0.0f, 4.0f},
            field("max_distance", "Distance", &rendering::ShadowSettings::max_distance) | attr::EnabledBy{"enabled"} |
                attr::Speed{1.0f} | attr::Range{10.0f, 1000.0f} | attr::Tooltip{"Nothing beyond this receives shadows"},
            field("split_lambda", "Near detail", &rendering::ShadowSettings::split_lambda) |
                attr::EnabledBy{"enabled"} | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"Higher spends more resolution close to the camera"},
            field("cascade_count", "Cascades", &rendering::ShadowSettings::cascade_count) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.05f} | attr::Range{1.0f, 4.0f} |
                attr::Tooltip{"More cascades keep distant shadows sharp and cost one pass each"},
            field("visualize_cascades", "Show cascades", &rendering::ShadowSettings::visualize_cascades) |
                attr::EnabledBy{"enabled"} | attr::Transient{});
    };
} // namespace star
