#include "star/platform/time/clock.hpp"

#include <algorithm>

#include <SDL3/SDL_timer.h>

namespace star::platform {
    Clock::Clock() : m_start_time(std::chrono::steady_clock::now()) {}

    void Clock::reset() {
        m_start_time = std::chrono::steady_clock::now();
    }

    f32 Clock::elapsed() const {
        const auto current = std::chrono::steady_clock::now();
        const auto duration = std::chrono::duration_cast<std::chrono::microseconds>(current - m_start_time);
        return static_cast<f32>(duration.count()) / 1'000'000.0f;
    }

    f64 Clock::elapsed_millis() const {
        const auto current = std::chrono::steady_clock::now();
        const auto duration = std::chrono::duration_cast<std::chrono::microseconds>(current - m_start_time);
        return static_cast<f64>(duration.count()) / 1'000.0;
    }

    u64 Clock::elapsed_micros() const {
        const auto current = std::chrono::steady_clock::now();
        const auto duration = std::chrono::duration_cast<std::chrono::microseconds>(current - m_start_time);
        return static_cast<u64>(duration.count());
    }

    FrameTimer::FrameTimer(const u32 target_fps)
        : m_last_frame_time(std::chrono::steady_clock::now()), m_target_fps(target_fps) {
        if (target_fps > 0) {
            m_target_frame_time = 1.0f / static_cast<f32>(target_fps);
        }
    }

    f32 FrameTimer::tick() {
        using Seconds = std::chrono::duration<f32>;
        if (m_target_fps > 0) {
            const auto early =
                Seconds{m_target_frame_time} - Seconds{std::chrono::steady_clock::now() - m_last_frame_time};
            const auto rest = static_cast<u64>(std::max(early.count(), 0.0f) * static_cast<f32>(SDL_NS_PER_SECOND));
            if (rest > 0)
                m_rests_deeply ? SDL_DelayNS(rest) : SDL_DelayPrecise(rest);
        }

        const auto now = std::chrono::steady_clock::now();
        m_delta_time = Seconds{now - m_last_frame_time}.count();
        m_last_frame_time = now;
        m_total_time += m_delta_time;
        ++m_frame_count;

        m_smoothed_delta_time =
            m_smoothed_delta_time * (1.0f - DELTA_TIME_SMOOTHING) + m_delta_time * DELTA_TIME_SMOOTHING;

        m_fps_accumulator += m_delta_time;
        ++m_fps_frame_count;
        if (m_fps_accumulator >= FPS_UPDATE_INTERVAL) {
            m_current_fps = static_cast<f32>(m_fps_frame_count) / m_fps_accumulator;
            m_fps_accumulator = 0.0f;
            m_fps_frame_count = 0;
        }
        return m_delta_time;
    }

    f32 FrameTimer::fps() const {
        return m_current_fps;
    }

    void FrameTimer::set_target_fps(const u32 target_fps) {
        m_target_fps = target_fps;
        if (target_fps > 0) {
            m_target_frame_time = 1.0f / static_cast<f32>(target_fps);
        } else {
            m_target_frame_time = 0.0f;
        }
    }

    void FrameTimer::reset() {
        m_last_frame_time = std::chrono::steady_clock::now();
        m_delta_time = 0.0f;
        m_smoothed_delta_time = 0.0f;
        m_total_time = 0.0f;
        m_frame_count = 0;
        m_fps_accumulator = 0.0f;
        m_fps_frame_count = 0;
        m_current_fps = 0.0f;
    }

} // namespace star::platform
