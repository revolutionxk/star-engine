#pragma once

#include "star/core/types.hpp"

namespace star::resources {
    enum class BuiltinShader : u8 {
        Material,
        ImGui,
        Sky,
        Skybox,
        SkyTransmittance,
        SkyMultiScatter,
        SkyView,
        SkyCapture,
        Debug,
        Grid,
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
        Copy,
        Ui,
        UiGradient,
        Count
    };
} // namespace star::resources
