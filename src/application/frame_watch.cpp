#include "star/application/frame_watch.hpp"

namespace star::application {
    constexpr f32 SLOW = 45.0f;
    constexpr f32 WELL = 54.0f;
    constexpr f32 SECONDS_TO_TELL = 5.0f;
    constexpr f32 LONGEST_FRAME = 0.5f;

    std::optional<FrameWatch::Change> FrameWatch::update(const f32 delta_time) {
        m_seconds_open += delta_time;
        if (delta_time > LONGEST_FRAME) {
            forget();
            return std::nullopt;
        }
        m_seconds += delta_time;
        ++m_frames;
        if (m_seconds < SECONDS_TO_TELL)
            return std::nullopt;

        const f32 seconds = m_seconds;
        const f32 frames_per_second = static_cast<f32>(m_frames) / seconds;
        forget();
        if (m_is_slow)
            m_slow_seconds += seconds;
        if (m_is_slow ? frames_per_second < WELL : frames_per_second >= SLOW)
            return std::nullopt;
        m_is_slow = !m_is_slow;
        const Change change{m_is_slow, frames_per_second, m_is_slow ? seconds : m_slow_seconds};
        m_slow_seconds = 0.0f;
        return change;
    }

    void FrameWatch::forget() noexcept {
        m_seconds = 0.0f;
        m_frames = 0;
    }
} // namespace star::application
