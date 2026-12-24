#pragma once

#include <optional>

#include "star/core/types.hpp"

namespace star::application {
    class FrameWatch {
      public:
        struct Change {
            bool is_slow{false};
            f32 frames_per_second{0.0f};
            f32 seconds{0.0f};
        };

        [[nodiscard]] std::optional<Change> update(f32 delta_time);
        void forget() noexcept;

        [[nodiscard]] f64 seconds_open() const noexcept {
            return m_seconds_open;
        }

      private:
        f64 m_seconds_open{0.0};
        f32 m_seconds{0.0f};
        u32 m_frames{0};
        f32 m_slow_seconds{0.0f};
        bool m_is_slow{false};
    };
} // namespace star::application
