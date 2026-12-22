#pragma once

#include <array>
#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    struct Texture;

    enum class ShaderPass : u8 {
        Color,
        Geometry,
        GeometryMasked,
        Shadow,
        ShadowMasked,
        Effect
    };

    inline constexpr std::size_t SHADER_PASS_COUNT = 6;

    enum class ShaderKind : u8 {
        Surface,
        Effect,
        Grade
    };

    struct ShaderParameter {
        enum class Kind : u8 {
            Value,
            Color,
            DataTexture,
            ColorTexture
        };

        std::string name;
        Kind kind{Kind::Value};
        Vector4 initial{0.0f, 0.0f, 0.0f, 0.0f};
        u8 numbers{4};
        u8 stage{0};

        [[nodiscard]] bool is_texture() const noexcept {
            return kind == Kind::DataTexture || kind == Kind::ColorTexture;
        }
    };

    struct ShaderInputs {
        struct Value {
            std::string name;
            Vector4 value;
        };

        struct Image {
            std::string name;
            Handle<Texture> texture;
        };

        std::vector<Value> values;
        std::vector<Image> images;

        [[nodiscard]] Vector4 value_of(const ShaderParameter& parameter) const;
        [[nodiscard]] Handle<Texture> image_of(const ShaderParameter& parameter) const;

        void set(const std::string& name, const Vector4& value);
        void set(const std::string& name, Handle<Texture> texture);
    };

    struct Shader {
        ShaderKind kind{ShaderKind::Surface};
        std::array<Handle<graphics::Shader>, SHADER_PASS_COUNT> programs{};
        std::vector<ShaderParameter> parameters;
        std::string problem;

        [[nodiscard]] Handle<graphics::Shader> program(const ShaderPass pass) const noexcept {
            return programs[static_cast<std::size_t>(pass)];
        }
    };
} // namespace star::resources
