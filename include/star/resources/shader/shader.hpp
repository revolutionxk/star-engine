#pragma once

#include <filesystem>

#include "star/core/handle.hpp"

namespace star::graphics {
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    struct Shader {
        Handle<graphics::Shader> handle;
        std::filesystem::path vertex_file;
        std::filesystem::path fragment_file;
    };
} // namespace star::resources
