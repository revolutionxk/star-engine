#pragma once

#include <string>

#include "star/core/types.hpp"
#include "star/ui/model.hpp"

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::application {
    class LoadingView {
      public:
        LoadingView(ui::Canvas& canvas, std::string title);
        ~LoadingView();

        LoadingView(const LoadingView&) = delete;
        LoadingView& operator=(const LoadingView&) = delete;

        void update(f32 progress, f32 delta_time);
        void leave();

        [[nodiscard]] bool is_leaving() const noexcept {
            return *m_is_leaving;
        }

        [[nodiscard]] bool is_gone() const noexcept {
            return m_seconds_left <= 0.0f;
        }

      private:
        ui::Canvas& m_canvas;
        f32 m_seconds_left;
        ui::Value<std::string> m_title;
        ui::Value<f32> m_fraction{0.0f};
        ui::Value<bool> m_is_leaving{false};
    };
} // namespace star::application
