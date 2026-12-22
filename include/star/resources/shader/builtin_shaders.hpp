#pragma once

#include "star/core/types.hpp"

namespace star::resources {
    enum class BuiltinShader : u8 {
        Material,
        ImGui,
        Atmosphere,
        Debug,
        Picking,
        Shadow,
        Tonemap,
        BloomDown,
        BloomUp,
        Fxaa,
        Ssao,
        SsaoBlur,
        Ssr,
        Taa,
        IblBrdf,
        IblIrradiance,
        IblPrefilter,
        LumReduce,
        Exposure,
        Count
    };
} // namespace star::resources
