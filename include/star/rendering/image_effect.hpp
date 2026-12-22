#pragma once

#include "star/resources/shader/shader.hpp"

namespace star::rendering {
    struct ImageEffect {
        Handle<resources::Shader> shader;
        resources::ShaderInputs inputs;
        bool enabled{true};
    };
} // namespace star::rendering
