#include "star/resources/shader/shader.hpp"

#include <algorithm>

namespace star::resources {
    Vector4 ShaderInputs::value_of(const ShaderParameter& parameter) const {
        const auto it = std::ranges::find(values, parameter.name, &Value::name);
        return it != values.end() ? it->value : parameter.initial;
    }

    Handle<Texture> ShaderInputs::image_of(const ShaderParameter& parameter) const {
        const auto it = std::ranges::find(images, parameter.name, &Image::name);
        return it != images.end() ? it->texture : Handle<Texture>{};
    }

    void ShaderInputs::set(const std::string& name, const Vector4& value) {
        if (const auto it = std::ranges::find(values, name, &Value::name); it != values.end())
            it->value = value;
        else
            values.push_back({name, value});
    }

    void ShaderInputs::set(const std::string& name, const Handle<Texture> texture) {
        if (const auto it = std::ranges::find(images, name, &Image::name); it != images.end())
            it->texture = texture;
        else
            images.push_back({name, texture});
    }
} // namespace star::resources
