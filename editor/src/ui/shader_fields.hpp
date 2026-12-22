#pragma once

#include <functional>

#include "properties.hpp"
#include "star/core/handle.hpp"

namespace star::resources {
    class ResourceManager;
    struct Shader;
    struct ShaderInputs;
} // namespace star::resources

namespace star::editor {
    void add_shader_fields(PropertyList& list, resources::ResourceManager& resources, Handle<resources::Shader> shader,
                           std::function<resources::ShaderInputs*()> inputs, const Edit& edit);
} // namespace star::editor
