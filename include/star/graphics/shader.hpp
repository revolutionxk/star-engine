#pragma once

#include <string>
#include <vector>

#include "star/core/types.hpp"

namespace star::graphics {
    enum class ShaderLanguage : u8 {
        None,
        Metal,
        SpirV,
        Glsl,
        Essl,
        Dxbc
    };

    struct ShaderDescriptor {
        enum class Stage : u8 {
            Vertex,
            Fragment,
            Compute
        };

        struct ShaderStage {
            Stage stage;
            std::vector<u8> bytecode;
        };

        std::vector<ShaderStage> stages;
        std::string name;
    };

    struct Shader;
} // namespace star::graphics
