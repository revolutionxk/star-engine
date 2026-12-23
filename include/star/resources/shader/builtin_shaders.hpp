#pragma once

#include "star/core/types.hpp"

namespace star::resources {
    enum class BuiltinShader : u8 {
        Color,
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
        DebugEdges,
        Grid,
        Picking,
        Shadow,
        ShadowMasked,
        Tonemap,
        BloomDown,
        BloomUp,
        Fxaa,
        HalfDepth,
        Ao,
        AoBlur,
        AoUpsample,
        Reflections,
        ReflectionsBlur,
        FogLight,
        FogSum,
        FogSky,
        Taa,
        IblBrdf,
        IblIrradiance,
        IblPrefilter,
        PanoramaFace,
        LumReduce,
        Exposure,
        Copy,
        Ui,
        UiGradient,
        Count
    };
} // namespace star::resources
