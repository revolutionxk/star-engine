#pragma once

#include <array>
#include <atomic>
#include <vector>

#include <miniaudio.h>

#include "star/audio/audio_engine.hpp"
#include "star/core/types.hpp"

namespace star::audio {
    class DelayLine {
      public:
        void open(u32 longest);
        [[nodiscard]] f32 read(f32 samples_ago) const noexcept;
        void write(f32 sample) noexcept;

      private:
        std::vector<f32> m_samples;
        u32 m_mask{0};
        u32 m_at{0};
    };

    struct Reverb {
        static constexpr std::size_t LINES = 8;
        static constexpr std::size_t DIFFUSERS = 4;

        ma_node_base base{};
        ma_engine* engine{nullptr};
        std::atomic<f32> wanted_volume{0.0f};
        std::atomic<f32> wanted_seconds{1.5f};
        std::atomic<f32> wanted_size{0.5f};
        std::atomic<f32> wanted_brightness{0.5f};
        ReverbSettings now;
        std::array<DelayLine, LINES> lines;
        std::array<f32, LINES> damped{};
        std::array<DelayLine, DIFFUSERS * 2> diffusers;
        std::array<DelayLine, 2> before;
        f32 phase{0.0f};
        u32 quiet_frames{0};
        bool is_open{false};

        [[nodiscard]] bool open(ma_engine& owner, ma_node* output);
        void close();
        void shape(const ReverbSettings& settings) noexcept;
    };
} // namespace star::audio
