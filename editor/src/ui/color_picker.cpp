#include "color_picker.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <spdlog/fmt/fmt.h>

#include "popups.hpp"
#include "star/platform/system.hpp"
#include "star/ui/canvas.hpp"

namespace star::editor {
    constexpr f32 COLDEST = 1500.0f;
    constexpr f32 HOTTEST = 15000.0f;

    Vector3 hsv_of(const Vector3& rgb) {
        const f32 value = std::max({rgb.x, rgb.y, rgb.z});
        const f32 spread = value - std::min({rgb.x, rgb.y, rgb.z});
        if (spread <= 0.0f)
            return {0.0f, 0.0f, value};

        f32 hue = 0.0f;
        if (value == rgb.x)
            hue = (rgb.y - rgb.z) / spread;
        else if (value == rgb.y)
            hue = 2.0f + (rgb.z - rgb.x) / spread;
        else
            hue = 4.0f + (rgb.x - rgb.y) / spread;
        hue /= 6.0f;
        return {hue < 0.0f ? hue + 1.0f : hue, spread / value, value};
    }

    Vector3 rgb_of(const Vector3& hsv) {
        const auto channel = [&hsv](const f32 shift) {
            const f32 position = std::fmod(shift + hsv.x * 6.0f, 6.0f);
            return hsv.z - hsv.z * hsv.y * std::clamp(std::min(position, 4.0f - position), 0.0f, 1.0f);
        };
        return {channel(5.0f), channel(3.0f), channel(1.0f)};
    }

    Vector3 color_of_temperature(const f32 kelvin) {
        const f32 t = kelvin / 100.0f;
        const auto unit = [](const f32 value) { return std::clamp(value / 255.0f, 0.0f, 1.0f); };
        const f32 red = t <= 66.0f ? 255.0f : 329.698727f * std::pow(t - 60.0f, -0.1332047592f);
        const f32 green =
            t <= 66.0f ? 99.4708026f * std::log(t) - 161.1195682f : 288.1221695f * std::pow(t - 60.0f, -0.0755148492f);
        const f32 blue = t >= 66.0f ? 255.0f : t <= 19.0f ? 0.0f : 138.5177312f * std::log(t - 10.0f) - 305.0447927f;
        return {unit(red), unit(green), unit(blue)};
    }

    ColorPicker::ColorPicker(ui::Canvas& canvas, Popups& popups) : m_popups(popups) {
        auto& model = canvas.create_model("color");
        model.show("shade_x", m_shade_x);
        model.show("shade_y", m_shade_y);
        model.show("hue", m_hue);
        model.show("alpha", m_opacity);
        model.show("heat", m_heat);
        model.show("has_alpha", m_has_alpha);
        model.show("has_dropper", m_has_dropper);
        model.show("pure", m_pure);
        model.show("code", m_code);
        model.show("kelvin", m_kelvin);
        model.on("pick_shade", [this](const f32 x, const f32 y) {
            m_hsv.y = x;
            m_hsv.z = 1.0f - y;
            apply();
        });
        model.on("pick_hue", [this](const f32 hue) {
            m_hsv.x = std::min(hue, 0.9999f);
            apply();
        });
        model.on("pick_alpha", [this](const f32 alpha) {
            m_alpha = alpha;
            apply();
        });
        model.on("pick_heat", [this](const f32 place) {
            const f32 kelvin = COLDEST * std::pow(HOTTEST / COLDEST, place);
            m_heat = place;
            m_kelvin = fmt::format("{:.0f} K", std::round(kelvin / 50.0f) * 50.0f);
            take(color_of_temperature(kelvin));
        });
        model.on("type_code", [this](const std::string& code) { type_code(code); });
        model.on("use_dropper", [this] {
            platform::pick_screen_color([this](const Vector3& rgb) {
                if (m_binding.set)
                    take(rgb);
            });
        });
    }

    void ColorPicker::open(const Vector2& at, Binding<Vector4> binding, const bool has_alpha,
                           std::function<void()> closed) {
        m_binding = std::move(binding);
        const auto start = m_binding.get();
        const f32 peak = std::max({start.x, start.y, start.z, 1.0f});
        m_hsv = hsv_of(Vector3{start.x, start.y, start.z} / peak);
        m_alpha = start.w;
        m_has_alpha = has_alpha;
        m_has_dropper = platform::can_pick_screen_color();
        m_heat = 0.0f;
        m_kelvin = std::string{};
        show();
        m_popups.open_view("color", at, [this, closed = std::move(closed)] {
            m_binding = {};
            closed();
        });
    }

    void ColorPicker::show() {
        const auto pure = rgb_of({m_hsv.x, 1.0f, 1.0f});
        const auto color = rgb_of(m_hsv);
        m_shade_x = m_hsv.y;
        m_shade_y = 1.0f - m_hsv.z;
        m_hue = m_hsv.x;
        m_opacity = m_alpha;
        m_pure = ui::css_color({pure.x, pure.y, pure.z, 1.0f});
        m_code = ui::css_color({color.x, color.y, color.z, 1.0f}).substr(0, 7);
    }

    void ColorPicker::apply() {
        const auto color = rgb_of(m_hsv);
        const auto current = m_binding.get();
        const f32 brightness = m_hsv.z >= 1.0f ? std::max({current.x, current.y, current.z, 1.0f}) : 1.0f;
        m_binding.set({color.x * brightness, color.y * brightness, color.z * brightness, m_alpha});
        show();
    }

    void ColorPicker::take(const Vector3& rgb) {
        m_hsv = hsv_of(rgb);
        apply();
    }

    void ColorPicker::type_code(const std::string& code) {
        if (code == *m_code || code.size() != 7 || code[0] != '#')
            return;
        char* end = nullptr;
        const auto packed = std::strtoul(code.c_str() + 1, &end, 16);
        if (*end != 0)
            return;
        const auto channel = [packed](const u32 shift) { return static_cast<f32>(packed >> shift & 0xff) / 255.0f; };
        take({channel(16), channel(8), channel(0)});
    }
} // namespace star::editor
