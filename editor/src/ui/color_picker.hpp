#pragma once

#include <functional>
#include <string>

#include "fields.hpp"
#include "star/ui/model.hpp"

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::editor {
    class Popups;

    [[nodiscard]] Vector3 hsv_of(const Vector3& rgb);
    [[nodiscard]] Vector3 rgb_of(const Vector3& hsv);
    [[nodiscard]] Vector3 color_of_temperature(f32 kelvin);

    class ColorPicker {
      public:
        ColorPicker(ui::Canvas& canvas, Popups& popups);

        void open(const Vector2& at, Binding<Vector4> binding, bool has_alpha, std::function<void()> closed);

      private:
        void apply();
        void show();
        void take(const Vector3& rgb);
        void type_code(const std::string& code);

        Popups& m_popups;
        Binding<Vector4> m_binding;
        Vector3 m_hsv{};
        f32 m_alpha{1.0f};

        ui::Value<f32> m_shade_x;
        ui::Value<f32> m_shade_y;
        ui::Value<f32> m_hue;
        ui::Value<f32> m_opacity;
        ui::Value<f32> m_heat;
        ui::Value<bool> m_has_alpha;
        ui::Value<bool> m_has_dropper;
        ui::Value<std::string> m_pure;
        ui::Value<std::string> m_code;
        ui::Value<std::string> m_kelvin;
    };
} // namespace star::editor
