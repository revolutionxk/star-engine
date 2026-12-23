#include "filter.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string_view>

#include <RmlUi/Core/Dictionary.h>

namespace star::ui {
    static Vector4 mixed(const f32 r, const f32 g, const f32 b, const f32 constant = 0.0f) {
        return {r, g, b, constant};
    }

    static ColorMatrix scaled(const f32 color, const f32 constant) {
        return {{mixed(color, 0.0f, 0.0f, constant), mixed(0.0f, color, 0.0f, constant),
                 mixed(0.0f, 0.0f, color, constant), Vector4{0.0f, 0.0f, 0.0f, 1.0f}}};
    }

    static ColorMatrix toward(const f32 amount, const std::array<Vector3, 3>& wanted) {
        ColorMatrix matrix;
        for (std::size_t row = 0; row < 3; ++row) {
            const auto& way = wanted[row];
            matrix.rows[row] = matrix.rows[row] * (1.0f - amount) + mixed(way.x, way.y, way.z) * amount;
        }
        return matrix;
    }

    static ColorMatrix hue_rotated(const f32 angle) {
        const f32 s = std::sin(angle);
        const f32 c = std::cos(angle);
        return {{mixed(0.213f + 0.787f * c - 0.213f * s, 0.715f - 0.715f * c - 0.715f * s,
                       0.072f - 0.072f * c + 0.928f * s),
                 mixed(0.213f - 0.213f * c + 0.143f * s, 0.715f + 0.285f * c + 0.140f * s,
                       0.072f - 0.072f * c - 0.283f * s),
                 mixed(0.213f - 0.213f * c - 0.787f * s, 0.715f - 0.715f * c + 0.715f * s,
                       0.072f + 0.928f * c + 0.072f * s),
                 Vector4{0.0f, 0.0f, 0.0f, 1.0f}}};
    }

    static ColorMatrix painted(const Rml::ColourbPremultiplied color) {
        const auto column = [](const u8 value) { return mixed(0.0f, 0.0f, 0.0f, static_cast<f32>(value) / 255.0f); };
        return {{column(color.red), column(color.green), column(color.blue), column(color.alpha)}};
    }

    ColorMatrix ColorMatrix::after(const ColorMatrix& first) const {
        ColorMatrix both;
        for (std::size_t row = 0; row < rows.size(); ++row)
            both.rows[row] = first.rows[0] * rows[row].x + first.rows[1] * rows[row].y + first.rows[2] * rows[row].z +
                             first.rows[3] * rows[row].w;
        return both;
    }

    static f32 amount_of(const Rml::Dictionary& parameters) {
        return std::clamp(Rml::Get(parameters, "value", 1.0f), 0.0f, 1.0f);
    }

    static f32 value_of(const Rml::Dictionary& parameters) {
        return Rml::Get(parameters, "value", 1.0f);
    }

    static ColorMatrix faded(const Rml::Dictionary& parameters) {
        ColorMatrix matrix;
        for (auto& row : matrix.rows)
            row = row * value_of(parameters);
        return matrix;
    }

    static ColorMatrix brightened(const Rml::Dictionary& parameters) {
        return scaled(value_of(parameters), 0.0f);
    }

    static ColorMatrix contrasted(const Rml::Dictionary& parameters) {
        return scaled(value_of(parameters), 0.5f - 0.5f * value_of(parameters));
    }

    static ColorMatrix inverted(const Rml::Dictionary& parameters) {
        return scaled(1.0f - 2.0f * amount_of(parameters), amount_of(parameters));
    }

    static ColorMatrix grayed(const Rml::Dictionary& parameters) {
        constexpr Vector3 light{0.2126f, 0.7152f, 0.0722f};
        return toward(amount_of(parameters), {light, light, light});
    }

    static ColorMatrix aged(const Rml::Dictionary& parameters) {
        return toward(amount_of(parameters), {Vector3{0.393f, 0.769f, 0.189f}, Vector3{0.349f, 0.686f, 0.168f},
                                              Vector3{0.272f, 0.534f, 0.131f}});
    }

    static ColorMatrix saturated(const Rml::Dictionary& parameters) {
        constexpr Vector3 light{0.213f, 0.715f, 0.072f};
        return toward(1.0f - value_of(parameters), {light, light, light});
    }

    static ColorMatrix turned(const Rml::Dictionary& parameters) {
        return hue_rotated(value_of(parameters));
    }

    static ColorMatrix tinted(const Rml::Dictionary& parameters) {
        const auto tint = Rml::Get(parameters, "color", Rml::Colourb{});
        const auto part = [](const u8 channel) { return static_cast<f32>(channel) / 255.0f; };
        return {{mixed(part(tint.red), 0.0f, 0.0f), mixed(0.0f, part(tint.green), 0.0f),
                 mixed(0.0f, 0.0f, part(tint.blue)), Vector4{0.0f, 0.0f, 0.0f, part(tint.alpha)}}};
    }

    static ColorMatrix light_as_alpha(const Rml::Dictionary&) {
        return {{Vector4{0.0f}, Vector4{0.0f}, Vector4{0.0f}, mixed(0.2126f, 0.7152f, 0.0722f)}};
    }

    static Filter blurred(const Rml::Dictionary& parameters) {
        return {.kind = Filter::Kind::Blur, .sigma = Rml::Get(parameters, "sigma", 1.0f)};
    }

    static Filter shadowed(const Rml::Dictionary& parameters) {
        const auto offset = Rml::Get(parameters, "offset", Rml::Vector2f{});
        return {.kind = Filter::Kind::DropShadow,
                .color = painted(Rml::Get(parameters, "color", Rml::Colourb{}).ToPremultiplied()),
                .sigma = Rml::Get(parameters, "sigma", 0.0f),
                .offset = {offset.x, offset.y}};
    }

    static Filter blended(const Rml::Dictionary& parameters) {
        return {.kind = Filter::Kind::Blend, .blend_mode = Rml::Get(parameters, "mode", 0)};
    }

    template <ColorMatrix (*Matrix)(const Rml::Dictionary&)>
    static Filter colored(const Rml::Dictionary& parameters) {
        return {.kind = Filter::Kind::Color, .color = Matrix(parameters)};
    }

    std::optional<Filter> make_filter(const Rml::String& name, const Rml::Dictionary& parameters) {
        static const std::map<std::string_view, Filter (*)(const Rml::Dictionary&)> FILTERS{
            {"blur", blurred},
            {"drop-shadow", shadowed},
            {"mix-blend", blended},
            {"opacity", colored<faded>},
            {"brightness", colored<brightened>},
            {"contrast", colored<contrasted>},
            {"invert", colored<inverted>},
            {"grayscale", colored<grayed>},
            {"sepia", colored<aged>},
            {"saturate", colored<saturated>},
            {"hue-rotate", colored<turned>},
            {"tint", colored<tinted>},
            {"luminance-to-alpha", colored<light_as_alpha>},
        };
        const auto it = FILTERS.find(name);
        return it != FILTERS.end() ? std::optional{it->second(parameters)} : std::nullopt;
    }
} // namespace star::ui
