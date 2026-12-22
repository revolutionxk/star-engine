#pragma once

#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"

namespace star::rendering {
    enum class Tonemap : u8 {
        Aces,
        Agx,
        Reinhard,
        Gt7,
        None,
    };

    inline constexpr reflection::attr::EnumOptions TONEMAPS{"ACES", "AgX", "Reinhard", "GT7", "None"};

    struct PostProcessSettings {
        bool enabled = true;

        f32 exposure = 1.0f;
        Tonemap tonemap = Tonemap::Aces;

        bool auto_exposure_enabled = true;
        f32 exposure_min_ev = -4.0f;
        f32 exposure_max_ev = 16.0f;
        f32 exposure_speed = 2.0f;

        bool bloom_enabled = true;
        f32 bloom_threshold = 1.1f;
        f32 bloom_knee = 0.5f;
        f32 bloom_intensity = 0.5f;
        f32 bloom_radius = 1.0f;

        bool fxaa_enabled = true;

        bool ssao_enabled = true;
        f32 ssao_radius = 0.6f;
        f32 ssao_power = 1.5f;
        f32 ssao_strength = 1.0f;
        f32 ssao_fade = 25.0f;

        bool ssr_enabled = true;
        f32 ssr_intensity = 1.0f;
        f32 ssr_max_distance = 8.0f;
        f32 ssr_thickness = 0.6f;

        bool taa_enabled = true;
        f32 taa_blend = 0.9f;

        [[nodiscard]] bool resolve_needs_fxaa() const noexcept {
            return enabled && fxaa_enabled && !taa_enabled;
        }
    };
} // namespace star::rendering

namespace star {
    template<>
    struct reflection::TypeInfo<rendering::PostProcessSettings> {
        static constexpr std::string_view name = "PostProcessSettings";
        static constexpr auto fields =
            std::make_tuple(field("enabled", &rendering::PostProcessSettings::enabled),
                            field("exposure", &rendering::PostProcessSettings::exposure),
                            field("tonemap", &rendering::PostProcessSettings::tonemap) | rendering::TONEMAPS,
                            field("auto_exposure", &rendering::PostProcessSettings::auto_exposure_enabled),
                            field("exposure_min_ev", &rendering::PostProcessSettings::exposure_min_ev),
                            field("exposure_max_ev", &rendering::PostProcessSettings::exposure_max_ev),
                            field("exposure_speed", &rendering::PostProcessSettings::exposure_speed),
                            field("bloom", &rendering::PostProcessSettings::bloom_enabled),
                            field("bloom_threshold", &rendering::PostProcessSettings::bloom_threshold),
                            field("bloom_knee", &rendering::PostProcessSettings::bloom_knee),
                            field("bloom_intensity", &rendering::PostProcessSettings::bloom_intensity),
                            field("bloom_radius", &rendering::PostProcessSettings::bloom_radius),
                            field("fxaa", &rendering::PostProcessSettings::fxaa_enabled),
                            field("ssao", &rendering::PostProcessSettings::ssao_enabled),
                            field("ssao_radius", &rendering::PostProcessSettings::ssao_radius),
                            field("ssao_power", &rendering::PostProcessSettings::ssao_power),
                            field("ssao_strength", &rendering::PostProcessSettings::ssao_strength),
                            field("ssao_fade", &rendering::PostProcessSettings::ssao_fade),
                            field("ssr", &rendering::PostProcessSettings::ssr_enabled),
                            field("ssr_intensity", &rendering::PostProcessSettings::ssr_intensity),
                            field("ssr_max_distance", &rendering::PostProcessSettings::ssr_max_distance),
                            field("ssr_thickness", &rendering::PostProcessSettings::ssr_thickness),
                            field("taa", &rendering::PostProcessSettings::taa_enabled),
                            field("taa_blend", &rendering::PostProcessSettings::taa_blend));
    };
} // namespace star
