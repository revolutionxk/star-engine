#include "voice_filter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace star::audio {
    constexpr u32 CHANNELS = 2;
    constexpr f32 OPEN_FREQUENCY = 20000.0f;
    constexpr f32 MUFFLED_FREQUENCY = 650.0f;
    constexpr f32 MUFFLED_VOLUME = 0.45f;
    constexpr f32 GLIDE_SECONDS = 0.04f;

    struct Muffled {
        f32 follow{1.0f};
        f32 mix{0.0f};
        f32 volume{1.0f};

        [[nodiscard]] static Muffled by(const f32 amount, const f32 rate) {
            const f32 frequency = OPEN_FREQUENCY * std::pow(MUFFLED_FREQUENCY / OPEN_FREQUENCY, amount);
            return {.follow = 1.0f - std::exp(-2.0f * std::numbers::pi_v<f32> * frequency / rate),
                    .mix = std::min(amount * 8.0f, 1.0f),
                    .volume = std::lerp(1.0f, MUFFLED_VOLUME, amount)};
        }
    };

    static void filter(ma_node* node, const f32** in, ma_uint32*, f32** out, ma_uint32* count) {
        auto& voice = *static_cast<VoiceFilter*>(node);
        const auto rate = static_cast<f32>(ma_engine_get_sample_rate(voice.engine));
        const u32 frames = *count;
        const f32 wanted_muffle = voice.wanted_muffle.load(std::memory_order_relaxed);
        const f32 wanted_wet = voice.wanted_wet.load(std::memory_order_relaxed);
        const f32 glide = voice.has_started ? std::min(static_cast<f32>(frames) / (rate * GLIDE_SECONDS), 1.0f) : 1.0f;
        voice.has_started = true;
        const auto from = Muffled::by(voice.muffle, rate);
        const f32 wet_before = voice.wet;
        voice.muffle += (wanted_muffle - voice.muffle) * glide;
        voice.wet += (wanted_wet - voice.wet) * glide;
        const auto to = Muffled::by(voice.muffle, rate);

        for (u32 i = 0; i < frames; ++i) {
            const f32 way = static_cast<f32>(i) / static_cast<f32>(frames);
            const f32 follow = std::lerp(from.follow, to.follow, way);
            const f32 mix = std::lerp(from.mix, to.mix, way);
            const f32 volume = std::lerp(from.volume, to.volume, way);
            const f32 wet = std::lerp(wet_before, voice.wet, way);
            for (u32 channel = 0; channel < CHANNELS; ++channel) {
                const f32 sample = in[0][i * CHANNELS + channel];
                voice.low[channel] += (sample - voice.low[channel]) * follow;
                voice.lower[channel] += (voice.low[channel] - voice.lower[channel]) * follow;
                const f32 heard = std::lerp(sample, voice.lower[channel], mix) * volume;
                out[VoiceFilter::DRY][i * CHANNELS + channel] = heard;
                out[VoiceFilter::WET][i * CHANNELS + channel] = heard * wet;
            }
        }
    }

    bool VoiceFilter::open(ma_engine& owner) {
        static constexpr ma_node_vtable vtable{&filter, nullptr, 1, 2, 0};
        constexpr ma_uint32 inputs[]{CHANNELS};
        constexpr ma_uint32 outputs[]{CHANNELS, CHANNELS};
        auto config = ma_node_config_init();
        config.vtable = &vtable;
        config.pInputChannels = inputs;
        config.pOutputChannels = outputs;
        engine = &owner;
        is_open = ma_node_init(ma_engine_get_node_graph(&owner), &config, nullptr, &base) == MA_SUCCESS;
        return is_open;
    }

    void VoiceFilter::close() {
        if (is_open)
            ma_node_uninit(&base, nullptr);
        is_open = false;
    }

    void VoiceFilter::shape(const f32 muffled, const f32 sent) noexcept {
        wanted_muffle.store(std::clamp(muffled, 0.0f, 1.0f), std::memory_order_relaxed);
        wanted_wet.store(std::max(sent, 0.0f), std::memory_order_relaxed);
    }
} // namespace star::audio
