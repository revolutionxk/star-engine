#pragma once

#include <string>

#include "star/core/types.hpp"
#include "star/ui/model.hpp"

namespace star::scripting {
    struct LoadingLook;
} // namespace star::scripting

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::runtime {
    class LoadingView {
      public:
        explicit LoadingView(ui::Canvas& canvas);
        ~LoadingView();

        LoadingView(const LoadingView&) = delete;
        LoadingView& operator=(const LoadingView&) = delete;

        void show(const scripting::LoadingLook& look, f32 delta_time);
        void leave();

      private:
        ui::Canvas& m_canvas;
        ui::Value<std::string> m_title;
        ui::Value<std::string> m_subtitle;
        ui::Value<std::string> m_background;
        ui::Value<f32> m_fraction{0.0f};
        ui::Value<bool> m_is_leaving{false};
    };
} // namespace star::runtime
