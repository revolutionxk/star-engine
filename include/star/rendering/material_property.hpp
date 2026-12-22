#pragma once
#include <string>
#include <string_view>
#include <variant>

#include "star/core/handle.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    struct Texture;
} // namespace star::graphics

namespace star::rendering::uniforms {
    inline constexpr std::string_view BASE_COLOR = "u_baseColor";
    inline constexpr std::string_view MATERIAL_PARAMS = "u_materialParams";
    inline constexpr std::string_view EMISSIVE_COLOR = "u_emissive";
} // namespace star::rendering::uniforms

namespace star::rendering {
    struct MaterialProperty {
        using Value = std::variant<float, Vector2, Vector3, Vector4, Matrix4, Handle<graphics::Texture>>;

        std::string name;
        Value value;

        u8 texture_stage{0};
    };
} // namespace star::rendering
