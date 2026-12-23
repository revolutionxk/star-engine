#pragma once

#include <vector>

#include "star/core/handle.hpp"
#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"
#include "star/rendering/image_effect.hpp"

namespace star::resources {
    struct Texture;
} // namespace star::resources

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

        f32 temperature = 0.0f;
        f32 tint = 0.0f;
        f32 contrast = 1.0f;
        f32 saturation = 1.0f;
        f32 vignette = 0.0f;
        f32 color_table_strength = 1.0f;
        Handle<resources::Texture> color_table;
        Handle<resources::Texture> zone_table;
        f32 zone_table_strength = 0.0f;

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

        std::vector<ImageEffect> effects;

        [[nodiscard]] bool resolve_needs_fxaa() const noexcept {
            return enabled && fxaa_enabled && !taa_enabled;
        }
    };
} // namespace star::rendering

namespace star {
    template<>
    struct reflection::TypeInfo<rendering::PostProcessSettings> {
        static constexpr std::string_view name = "PostProcessSettings";
        static constexpr auto fields = std::make_tuple(
            field("enabled", "Image effects", &rendering::PostProcessSettings::enabled) | attr::Group{"Image"},
            field("exposure", "Exposure", &rendering::PostProcessSettings::exposure) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.01f} | attr::Range{0.05f, 8.0f} |
                attr::Tooltip{"Brightness before tone mapping. It multiplies automatic exposure"},
            field("tonemap", "Tone mapping", &rendering::PostProcessSettings::tonemap) | attr::EnabledBy{"enabled"} |
                rendering::TONEMAPS |
                attr::Tooltip{
                    "ACES is punchy, AgX keeps the hue of highlights, Reinhard is flat and GT7 looks like film"},
            field("auto_exposure", "Automatic exposure", &rendering::PostProcessSettings::auto_exposure_enabled) |
                attr::EnabledBy{"enabled"} | attr::Tooltip{"Adapts to the brightness of the scene, like an eye"},
            field("exposure_min_ev", "Darkest EV", &rendering::PostProcessSettings::exposure_min_ev) |
                attr::EnabledBy{"auto_exposure"} | attr::Speed{0.1f} | attr::Range{-16.0f, 24.0f},
            field("exposure_max_ev", "Brightest EV", &rendering::PostProcessSettings::exposure_max_ev) |
                attr::EnabledBy{"auto_exposure"} | attr::Speed{0.1f} | attr::Range{-16.0f, 24.0f},
            field("exposure_speed", "Adaptation speed", &rendering::PostProcessSettings::exposure_speed) |
                attr::EnabledBy{"auto_exposure"} | attr::Speed{0.05f} | attr::Range{0.1f, 16.0f},
            field("temperature", "Temperature", &rendering::PostProcessSettings::temperature) | attr::Group{"Color"} |
                attr::EnabledBy{"enabled"} | attr::Speed{0.01f} | attr::Range{-1.0f, 1.0f} |
                attr::Tooltip{"Below 0 is colder and above is warmer"},
            field("tint", "Tint", &rendering::PostProcessSettings::tint) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.01f} | attr::Range{-1.0f, 1.0f} | attr::Tooltip{"From green to magenta"},
            field("contrast", "Contrast", &rendering::PostProcessSettings::contrast) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.01f} | attr::Range{0.0f, 2.0f},
            field("saturation", "Saturation", &rendering::PostProcessSettings::saturation) |
                attr::EnabledBy{"enabled"} | attr::Speed{0.01f} | attr::Range{0.0f, 2.0f},
            field("vignette", "Vignette", &rendering::PostProcessSettings::vignette) | attr::EnabledBy{"enabled"} |
                attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} | attr::Tooltip{"Darkens the corners"},
            field("color_table_strength", "Table strength", &rendering::PostProcessSettings::color_table_strength) |
                attr::EnabledBy{"enabled"} | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much of the color table is used"},
            field("bloom", "Bloom", &rendering::PostProcessSettings::bloom_enabled) | attr::Group{"Bloom"},
            field("bloom_threshold", "Threshold", &rendering::PostProcessSettings::bloom_threshold) |
                attr::EnabledBy{"bloom"} | attr::Speed{0.01f} | attr::Range{0.0f, 10.0f} |
                attr::Tooltip{"Brightness from which pixels glow"},
            field("bloom_knee", "Softness", &rendering::PostProcessSettings::bloom_knee) | attr::EnabledBy{"bloom"} |
                attr::Speed{0.01f} | attr::Range{0.0f, 2.0f},
            field("bloom_intensity", "Intensity", &rendering::PostProcessSettings::bloom_intensity) |
                attr::EnabledBy{"bloom"} | attr::Speed{0.01f} | attr::Range{0.0f, 4.0f},
            field("bloom_radius", "Radius", &rendering::PostProcessSettings::bloom_radius) | attr::EnabledBy{"bloom"} |
                attr::Speed{0.02f} | attr::Range{0.2f, 4.0f},
            field("taa", "Temporal smoothing", &rendering::PostProcessSettings::taa_enabled) | attr::Group{"Edges"} |
                attr::Tooltip{"Blends frames over time. Cleaner than FXAA, which is used when this is off"},
            field("taa_blend", "History weight", &rendering::PostProcessSettings::taa_blend) | attr::EnabledBy{"taa"} |
                attr::Speed{0.005f} | attr::Range{0.0f, 0.98f} |
                attr::Tooltip{"Higher is steadier and leaves more ghosting in motion"},
            field("fxaa", "FXAA", &rendering::PostProcessSettings::fxaa_enabled),
            field("ssao", "Ambient occlusion", &rendering::PostProcessSettings::ssao_enabled) |
                attr::Group{"Contact shadows"} | attr::Tooltip{"Darkens creases and places where surfaces touch"},
            field("ssao_strength", "Strength", &rendering::PostProcessSettings::ssao_strength) |
                attr::EnabledBy{"ssao"} | attr::Speed{0.02f} | attr::Range{0.0f, 2.0f},
            field("ssao_radius", "Radius", &rendering::PostProcessSettings::ssao_radius) | attr::EnabledBy{"ssao"} |
                attr::Speed{0.01f} | attr::Range{0.05f, 4.0f},
            field("ssao_power", "Contrast", &rendering::PostProcessSettings::ssao_power) | attr::EnabledBy{"ssao"} |
                attr::Speed{0.05f} | attr::Range{0.1f, 6.0f},
            field("ssao_fade", "Fade distance", &rendering::PostProcessSettings::ssao_fade) | attr::EnabledBy{"ssao"} |
                attr::Speed{0.5f} | attr::Range{2.0f, 200.0f},
            field("ssr", "Reflections", &rendering::PostProcessSettings::ssr_enabled) | attr::Group{"Reflections"} |
                attr::Tooltip{"Metal reflects what is on the screen"},
            field("ssr_intensity", "Intensity", &rendering::PostProcessSettings::ssr_intensity) |
                attr::EnabledBy{"ssr"} | attr::Speed{0.02f} | attr::Range{0.0f, 2.0f},
            field("ssr_max_distance", "Distance", &rendering::PostProcessSettings::ssr_max_distance) |
                attr::EnabledBy{"ssr"} | attr::Speed{0.1f} | attr::Range{0.5f, 50.0f},
            field("ssr_thickness", "Thickness", &rendering::PostProcessSettings::ssr_thickness) |
                attr::EnabledBy{"ssr"} | attr::Speed{0.01f} | attr::Range{0.05f, 4.0f});
    };
} // namespace star
