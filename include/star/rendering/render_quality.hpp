#pragma once

#include <optional>

#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"

namespace star::rendering {
    enum class QualityLevel : u8 {
        Low,
        Medium,
        High,
        Ultra,
    };

    enum class Detail : u8 {
        Off,
        Low,
        Medium,
        High,
        Ultra,
    };

    inline constexpr reflection::attr::EnumOptions QUALITY_LEVELS{"Low", "Medium", "High", "Ultra"};
    inline constexpr reflection::attr::EnumOptions DETAILS{"Off", "Low", "Medium", "High", "Ultra"};

    struct RenderQuality {
        f32 render_scale = 1.0f;
        Detail shadows = Detail::High;
        Detail occlusion = Detail::High;
        Detail reflections = Detail::High;
        Detail indirect_light = Detail::High;
        Detail fog = Detail::High;
        Detail clouds = Detail::High;
        Detail particles = Detail::High;
        Detail decals = Detail::High;
        Detail depth_of_field = Detail::High;
        Detail motion_blur = Detail::High;
        QualityLevel models = QualityLevel::High;
        QualityLevel textures = QualityLevel::High;
        QualityLevel shaders = QualityLevel::High;

        [[nodiscard]] static RenderQuality of(QualityLevel level);
        [[nodiscard]] std::optional<QualityLevel> level() const;

        bool operator==(const RenderQuality&) const = default;
    };
} // namespace star::rendering

namespace star {
    template<>
    struct reflection::TypeInfo<rendering::RenderQuality> {
        static constexpr std::string_view name = "RenderQuality";
        static constexpr auto fields = std::make_tuple(
            field("render_scale", "Resolution", &rendering::RenderQuality::render_scale) | attr::Speed{0.005f} |
                attr::Range{0.5f, 1.0f} |
                attr::Tooltip{"Share of the screen that is drawn. The rest is rebuilt from the frames before"},
            field("shadows", "Shadows", &rendering::RenderQuality::shadows) | rendering::DETAILS |
                attr::Tooltip{"Sharpness and softness of shadows, and how far they reach"},
            field("occlusion", "Contact shadows", &rendering::RenderQuality::occlusion) | rendering::DETAILS |
                attr::Tooltip{"Darkens creases and places where surfaces touch"},
            field("reflections", "Reflections", &rendering::RenderQuality::reflections) | rendering::DETAILS |
                attr::Tooltip{"Polished surfaces reflect what is on the screen"},
            field("indirect_light", "Bounced light", &rendering::RenderQuality::indirect_light) | rendering::DETAILS |
                attr::Tooltip{"Light that surfaces pass to each other inside indirect light volumes"},
            field("fog", "Fog", &rendering::RenderQuality::fog) | rendering::DETAILS |
                attr::Tooltip{"Light crossing the air"},
            field("clouds", "Clouds", &rendering::RenderQuality::clouds) | rendering::DETAILS |
                attr::Tooltip{"How finely they are drawn in the sky. Their shadows do not change"},
            field("particles", "Particles", &rendering::RenderQuality::particles) | rendering::DETAILS |
                attr::Tooltip{"How many there are, and whether light reaches them"},
            field("decals", "Decals", &rendering::RenderQuality::decals) | rendering::DETAILS |
                attr::Tooltip{"Marks on surfaces. Low leaves out their relief and the small ones"},
            field("depth_of_field", "Depth of field", &rendering::RenderQuality::depth_of_field) | rendering::DETAILS |
                attr::Tooltip{"How clean the blur is, in cameras that have it"},
            field("motion_blur", "Motion blur", &rendering::RenderQuality::motion_blur) | rendering::DETAILS |
                attr::Tooltip{"How clean the blur is, in cameras that have it"},
            field("models", "Models", &rendering::RenderQuality::models) | rendering::QUALITY_LEVELS |
                attr::Tooltip{"How close they keep every triangle, and how small they get before they are left out"},
            field("textures", "Textures", &rendering::RenderQuality::textures) | rendering::QUALITY_LEVELS |
                attr::Tooltip{"The largest size of a texture: 1024, 2048, 4096 or no limit"},
            field("shaders", "Project shaders", &rendering::RenderQuality::shaders) | rendering::QUALITY_LEVELS |
                attr::Tooltip{"What quality() answers in the shaders of the project"});
    };
} // namespace star
