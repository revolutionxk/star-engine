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
        Count,
    };

    inline constexpr const char* TONEMAP_NAMES[] = {"ACES", "AgX", "Reinhard", "GT7", "None"};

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
            std::make_tuple(field("Enabled", &rendering::PostProcessSettings::enabled),
                            field("Exposure", &rendering::PostProcessSettings::exposure),
                            field("Tonemap", &rendering::PostProcessSettings::tonemap),
                            field("AutoExposure", &rendering::PostProcessSettings::auto_exposure_enabled),
                            field("ExposureMinEv", &rendering::PostProcessSettings::exposure_min_ev),
                            field("ExposureMaxEv", &rendering::PostProcessSettings::exposure_max_ev),
                            field("ExposureSpeed", &rendering::PostProcessSettings::exposure_speed),
                            field("Bloom", &rendering::PostProcessSettings::bloom_enabled),
                            field("BloomThreshold", &rendering::PostProcessSettings::bloom_threshold),
                            field("BloomKnee", &rendering::PostProcessSettings::bloom_knee),
                            field("BloomIntensity", &rendering::PostProcessSettings::bloom_intensity),
                            field("BloomRadius", &rendering::PostProcessSettings::bloom_radius),
                            field("Fxaa", &rendering::PostProcessSettings::fxaa_enabled),
                            field("Ssao", &rendering::PostProcessSettings::ssao_enabled),
                            field("SsaoRadius", &rendering::PostProcessSettings::ssao_radius),
                            field("SsaoPower", &rendering::PostProcessSettings::ssao_power),
                            field("SsaoStrength", &rendering::PostProcessSettings::ssao_strength),
                            field("SsaoFade", &rendering::PostProcessSettings::ssao_fade),
                            field("Ssr", &rendering::PostProcessSettings::ssr_enabled),
                            field("SsrIntensity", &rendering::PostProcessSettings::ssr_intensity),
                            field("SsrMaxDistance", &rendering::PostProcessSettings::ssr_max_distance),
                            field("SsrThickness", &rendering::PostProcessSettings::ssr_thickness),
                            field("Taa", &rendering::PostProcessSettings::taa_enabled),
                            field("TaaBlend", &rendering::PostProcessSettings::taa_blend));
    };
} // namespace star
