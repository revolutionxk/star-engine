#pragma once

#include "star/core/types.hpp"

namespace star::resources {
    enum class BuiltinShader : u8 {
        Material,
        Geometry,
        GeometryMasked,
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
        ShadowMasked,
        Tonemap,
        BloomDown,
        BloomUp,
        Fxaa,
        AoDepth,
        Ao,
        AoBlur,
        AoUpsample,
        Reflections,
        ReflectionsBlur,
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
