#pragma once

#include <memory>
#include <string>

#include "star/core/types.hpp"
#include "star/runtime/loading_view.hpp"

namespace star::scripting {
    class ScriptHost;
} // namespace star::scripting

namespace star::runtime {
    class LoadingScreen {
      public:
        struct News {
            f32 read{1.0f};
            f32 read_share{0.0f};
            bool is_settling{false};
            bool is_ready{false};
        };

        void start(bool is_wanted, bool opens_now);
        void update(const News& news, f32 delta_time, ui::Canvas* canvas, scripting::ScriptHost* scripts);
        void stop(scripting::ScriptHost* scripts);

        void set_title(std::string title) {
            m_title = std::move(title);
        }

        [[nodiscard]] bool is_open() const noexcept {
            return m_is_open;
        }

        [[nodiscard]] bool covers() const noexcept {
            return m_is_open && !m_is_leaving;
        }

        [[nodiscard]] bool has_steps_left() const noexcept {
            return m_steps_left > 0;
        }

      private:
        std::string m_title;
        std::unique_ptr<LoadingView> m_view;
        f32 m_seconds{0.0f};
        f32 m_seconds_to_leave{0.0f};
        u32 m_steps_left{0};
        bool m_is_wanted{false};
        bool m_is_open{false};
        bool m_is_leaving{false};
    };
} // namespace star::runtime
