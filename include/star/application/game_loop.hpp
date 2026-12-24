#pragma once

#include <functional>

#include "star/core/types.hpp"
#include "star/platform/time/clock.hpp"

namespace star::application {
    struct GameLoopConfig {
        f32 fixed_timestep{1.0f / 60.0f};
        f32 max_frame_time{0.25f};
        u32 max_fixed_steps{60};
        u32 target_fps{0};
        bool rests_deeply{false};
    };

    class GameLoop {
      public:
        using FixedUpdateCallback = std::function<void(f32 fixed_dt)>;
        using UpdateCallback = std::function<void(f32 dt)>;
        using RenderCallback = std::function<void(f32 alpha)>;

        explicit GameLoop(const GameLoopConfig& config = {});
        ~GameLoop() = default;

        GameLoop(const GameLoop&) = delete;
        GameLoop& operator=(const GameLoop&) = delete;

        void run(const FixedUpdateCallback& fixed_update, const UpdateCallback& update, const RenderCallback& render,
                 const std::function<bool()>& should_continue);

        void step();

        f32 tick();

        [[nodiscard]] f32 delta_time() const {
            return m_delta_time;
        }

        [[nodiscard]] f32 interpolation_alpha() const {
            return m_alpha;
        }

        [[nodiscard]] f32 fps() const;
        void set_target_fps(u32 fps);

        [[nodiscard]] u32 target_fps() const noexcept {
            return m_config.target_fps;
        }

        void set_fixed_rate(u32 steps_per_second);

        [[nodiscard]] const GameLoopConfig& config() const {
            return m_config;
        }

        void set_config(const GameLoopConfig& config);

      private:
        GameLoopConfig m_config;
        FixedUpdateCallback m_fixed_update;
        UpdateCallback m_update;
        RenderCallback m_render;
        platform::FrameTimer m_frame_timer;
        f32 m_delta_time{0.0f};
        f32 m_accumulator{0.0f};
        f32 m_alpha{0.0f};
    };
} // namespace star::application
