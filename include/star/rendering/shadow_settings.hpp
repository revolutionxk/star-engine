#pragma once

#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"

namespace star::rendering {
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
            field("Enabled", &rendering::ShadowSettings::enabled),
            field("DepthBias", &rendering::ShadowSettings::depth_bias),
            field("NormalBias", &rendering::ShadowSettings::normal_bias),
            field("MaxDistance", &rendering::ShadowSettings::max_distance),
            field("SplitLambda", &rendering::ShadowSettings::split_lambda),
            field("CascadeCount", &rendering::ShadowSettings::cascade_count),
            field("VisualizeCascades", &rendering::ShadowSettings::visualize_cascades) | attr::Transient{});
    };
} // namespace star
