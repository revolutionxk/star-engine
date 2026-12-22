#pragma once

#include <functional>
#include <memory>

#include "star/core/common.hpp"

namespace star::platform::macos {
    class TitleBar {
      public:
        TitleBar(void* window, std::function<bool(const Vector2&)> is_drag_area);
        ~TitleBar();

        TitleBar(const TitleBar&) = delete;
        TitleBar& operator=(const TitleBar&) = delete;

        [[nodiscard]] f32 buttons_width() const;

      private:
        struct State;
        std::unique_ptr<State> m_state;
    };

    class MenuFrames {
      public:
        explicit MenuFrames(std::function<void()> draw);
        ~MenuFrames();

        MenuFrames(const MenuFrames&) = delete;
        MenuFrames& operator=(const MenuFrames&) = delete;

      private:
        struct State;
        std::unique_ptr<State> m_state;
    };

    void set_edited(void* window, bool edited);
} // namespace star::platform::macos
