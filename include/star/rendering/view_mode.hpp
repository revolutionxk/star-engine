#pragma once

#include <array>
#include <string_view>

#include "star/core/types.hpp"

namespace star::rendering {
    enum class ViewMode : u8 {
        Lit,
        Wireframe,
        LitWithEdges,
        LightOnly,
        BaseColor,
        Normals,
        Roughness,
        Metallic,
        Occlusion,
        Reflections,
        Depth,
        Motion,
        LightCount,
        Cascades
    };

    inline constexpr std::array<std::string_view, 14> VIEW_MODE_NAMES{
        "Lit",      "Wireframe", "Lit and edges", "Light only", "Base color", "Normals",     "Roughness",
        "Metallic", "Occlusion", "Reflections",   "Depth",      "Motion",     "Light count", "Cascades"};

    [[nodiscard]] constexpr bool shows_light(const ViewMode mode) noexcept {
        return mode == ViewMode::Lit || mode == ViewMode::LitWithEdges || mode == ViewMode::LightOnly;
    }
} // namespace star::rendering
