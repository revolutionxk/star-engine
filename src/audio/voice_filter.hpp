#pragma once

#include <array>
#include <atomic>

#include <miniaudio.h>

#include "star/core/types.hpp"

namespace star::audio {
    struct VoiceFilter {
        static constexpr u32 DRY = 0;
        static constexpr u32 WET = 1;

        ma_node_base base{};
        ma_engine* engine{nullptr};
        std::atomic<f32> wanted_muffle{0.0f};
        std::atomic<f32> wanted_wet{0.0f};
        f32 muffle{0.0f};
        f32 wet{0.0f};
        std::array<f32, 2> low{};
        std::array<f32, 2> lower{};
        bool has_started{false};
        bool is_open{false};

        [[nodiscard]] bool open(ma_engine& engine);
        void close();
        void shape(f32 muffled, f32 sent) noexcept;
    };
} // namespace star::audio
