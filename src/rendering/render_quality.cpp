#include "star/rendering/render_quality.hpp"

#include <array>

namespace star::rendering {
    RenderQuality RenderQuality::of(const QualityLevel level) {
        switch (level) {
            case QualityLevel::Low:
                return {.render_scale = 0.67f,
                        .shadows = Detail::Low,
                        .occlusion = Detail::Low,
                        .reflections = Detail::Off,
                        .indirect_light = Detail::Low,
                        .fog = Detail::Low,
                        .clouds = Detail::Low,
                        .particles = Detail::Low,
                        .decals = Detail::Low,
                        .depth_of_field = Detail::Low,
                        .motion_blur = Detail::Off,
                        .models = level,
                        .textures = level,
                        .shaders = level};
            case QualityLevel::Medium:
                return {.render_scale = 0.8f,
                        .shadows = Detail::Medium,
                        .occlusion = Detail::Medium,
                        .reflections = Detail::Low,
                        .indirect_light = Detail::Medium,
                        .fog = Detail::Medium,
                        .clouds = Detail::Medium,
                        .particles = Detail::Medium,
                        .decals = Detail::Medium,
                        .depth_of_field = Detail::Medium,
                        .motion_blur = Detail::Medium,
                        .models = level,
                        .textures = level,
                        .shaders = level};
            case QualityLevel::High:
                return {};
            case QualityLevel::Ultra:
                return {.shadows = Detail::Ultra,
                        .occlusion = Detail::Ultra,
                        .reflections = Detail::Ultra,
                        .indirect_light = Detail::Ultra,
                        .fog = Detail::Ultra,
                        .clouds = Detail::Ultra,
                        .particles = Detail::Ultra,
                        .decals = Detail::Ultra,
                        .depth_of_field = Detail::Ultra,
                        .motion_blur = Detail::Ultra,
                        .models = level,
                        .textures = level,
                        .shaders = level};
        }
        return {};
    }

    std::optional<QualityLevel> RenderQuality::level() const {
        for (const auto level : {QualityLevel::Low, QualityLevel::Medium, QualityLevel::High, QualityLevel::Ultra})
            if (*this == of(level))
                return level;
        return std::nullopt;
    }
} // namespace star::rendering
