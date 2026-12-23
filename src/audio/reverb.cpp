#include "reverb.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>

namespace star::audio {
    constexpr u32 CHANNELS = 2;
    constexpr std::array<f32, Reverb::LINES> LINE_SECONDS{0.0371f, 0.0411f, 0.0473f, 0.0533f,
                                                          0.0617f, 0.0709f, 0.0797f, 0.0887f};
    constexpr std::array<f32, Reverb::DIFFUSERS> DIFFUSER_SECONDS{0.0022f, 0.0036f, 0.0051f, 0.0077f};
    constexpr f32 SMALLEST = 0.2f;
    constexpr f32 LARGEST = 1.7f;
    constexpr f32 LONGEST_START = 0.045f;
    constexpr f32 DIFFUSION = 0.62f;
    constexpr f32 SWAY_SECONDS = 0.00012f;
    constexpr f32 SWAY_FREQUENCY = 0.7f;
    constexpr f32 GLIDE_SECONDS = 0.35f;
    constexpr f32 SILENCE = 1e-5f;
    constexpr f32 LEVEL = 0.32f;

    void DelayLine::open(const u32 longest) {
        m_samples.assign(std::bit_ceil(longest + 4), 0.0f);
        m_mask = static_cast<u32>(m_samples.size()) - 1;
        m_at = 0;
    }

    f32 DelayLine::read(const f32 samples_ago) const noexcept {
        const auto whole = static_cast<u32>(samples_ago);
        const f32 part = samples_ago - static_cast<f32>(whole);
        return std::lerp(m_samples[(m_at - whole) & m_mask], m_samples[(m_at - whole - 1) & m_mask], part);
    }

    void DelayLine::write(const f32 sample) noexcept {
        m_at = (m_at + 1) & m_mask;
        m_samples[m_at] = sample;
    }

    static f32 diffuse(const std::span<DelayLine> passes, const f32 rate, f32 sample) {
        for (std::size_t i = 0; i < passes.size(); ++i) {
            const f32 held = passes[i].read(DIFFUSER_SECONDS[i] * rate);
            const f32 fed = sample + held * DIFFUSION;
            passes[i].write(fed);
            sample = held - fed * DIFFUSION;
        }
        return sample;
    }

    static f32 loudest(const f32* samples, const u32 count) {
        f32 peak = 0.0f;
        for (u32 i = 0; i < count; ++i)
            peak = std::max(peak, std::abs(samples[i]));
        return peak;
    }

    static void echo(ma_node* node, const f32** in, ma_uint32*, f32** out, ma_uint32* count) {
        auto& reverb = *static_cast<Reverb*>(node);
        const auto rate = static_cast<f32>(ma_engine_get_sample_rate(reverb.engine));
        const u32 frames = *count;
        const bool is_silent = !in || loudest(in[0], frames * CHANNELS) < SILENCE;
        if (is_silent && static_cast<f32>(reverb.quiet_frames) > rate * (reverb.now.seconds + 0.5f)) {
            std::fill_n(out[0], frames * CHANNELS, 0.0f);
            return;
        }

        const f32 glide = std::min(static_cast<f32>(frames) / (rate * GLIDE_SECONDS), 1.0f);
        const auto before = reverb.now;
        auto& now = reverb.now;
        now.volume += (reverb.wanted_volume.load(std::memory_order_relaxed) - now.volume) * glide;
        now.seconds += (reverb.wanted_seconds.load(std::memory_order_relaxed) - now.seconds) * glide;
        now.size += (reverb.wanted_size.load(std::memory_order_relaxed) - now.size) * glide;
        now.brightness += (reverb.wanted_brightness.load(std::memory_order_relaxed) - now.brightness) * glide;

        std::array<f32, Reverb::LINES> gains;
        const f32 size_now = std::lerp(SMALLEST, LARGEST, now.size);
        const f32 size_before = std::lerp(SMALLEST, LARGEST, before.size);
        for (std::size_t line = 0; line < Reverb::LINES; ++line)
            gains[line] = std::pow(10.0f, -3.0f * LINE_SECONDS[line] * size_now / std::max(now.seconds, 0.05f));
        const f32 damping = std::exp(-2.0f * std::numbers::pi_v<f32> *
                                     std::lerp(900.0f, 14000.0f, now.brightness * now.brightness) / rate);
        const f32 turn = 2.0f * std::numbers::pi_v<f32> * SWAY_FREQUENCY / rate;
        const f32 start = LONGEST_START * now.size * rate + 1.0f;

        for (u32 i = 0; i < frames; ++i) {
            const f32 way = static_cast<f32>(i) / static_cast<f32>(frames);
            const f32 size = std::lerp(size_before, size_now, way) * rate;
            std::array<f32, CHANNELS> fed{};
            for (u32 channel = 0; channel < CHANNELS; ++channel) {
                reverb.before[channel].write(in ? in[0][i * CHANNELS + channel] : 0.0f);
                fed[channel] =
                    diffuse(std::span{reverb.diffusers}.subspan(channel * Reverb::DIFFUSERS, Reverb::DIFFUSERS), rate,
                            reverb.before[channel].read(start));
            }

            std::array<f32, Reverb::LINES> heard;
            f32 sum = 0.0f;
            const f32 sway = std::sin(reverb.phase) * SWAY_SECONDS * rate;
            for (std::size_t line = 0; line < Reverb::LINES; ++line) {
                const f32 moved = line % 2 == 0 ? sway : -sway;
                const f32 sample = reverb.lines[line].read(LINE_SECONDS[line] * size + moved);
                reverb.damped[line] = std::lerp(sample, reverb.damped[line], damping);
                heard[line] = reverb.damped[line] * gains[line];
                sum += heard[line];
            }
            sum *= 2.0f / static_cast<f32>(Reverb::LINES);
            for (std::size_t line = 0; line < Reverb::LINES; ++line)
                reverb.lines[line].write(fed[line % 2] + heard[line] - sum);

            const f32 volume = std::lerp(before.volume, now.volume, way) * LEVEL;
            out[0][i * CHANNELS] = (heard[0] - heard[2] + heard[4] - heard[6]) * volume;
            out[0][i * CHANNELS + 1] = (heard[1] - heard[3] + heard[5] - heard[7]) * volume;
            reverb.phase += turn;
        }
        reverb.phase = std::fmod(reverb.phase, 2.0f * std::numbers::pi_v<f32>);
        reverb.quiet_frames = is_silent ? reverb.quiet_frames + frames : 0;
    }

    bool Reverb::open(ma_engine& owner, ma_node* output) {
        const auto rate = static_cast<f32>(ma_engine_get_sample_rate(&owner));
        const auto samples = [rate](const f32 seconds) { return static_cast<u32>(seconds * rate) + 16; };
        for (std::size_t i = 0; i < LINES; ++i)
            lines[i].open(samples(LINE_SECONDS[i] * LARGEST));
        for (std::size_t i = 0; i < diffusers.size(); ++i)
            diffusers[i].open(samples(DIFFUSER_SECONDS[i % DIFFUSERS]));
        for (auto& line : before)
            line.open(samples(LONGEST_START));

        static constexpr ma_node_vtable vtable{&echo, nullptr, 1, 1,
                                               MA_NODE_FLAG_CONTINUOUS_PROCESSING | MA_NODE_FLAG_ALLOW_NULL_INPUT};
        constexpr ma_uint32 channels[]{CHANNELS};
        auto config = ma_node_config_init();
        config.vtable = &vtable;
        config.pInputChannels = channels;
        config.pOutputChannels = channels;
        engine = &owner;
        is_open = ma_node_init(ma_engine_get_node_graph(&owner), &config, nullptr, &base) == MA_SUCCESS;
        if (is_open)
            ma_node_attach_output_bus(&base, 0, output, 0);
        return is_open;
    }

    void Reverb::close() {
        if (is_open)
            ma_node_uninit(&base, nullptr);
        is_open = false;
    }

    void Reverb::shape(const ReverbSettings& settings) noexcept {
        wanted_volume.store(std::max(settings.volume, 0.0f), std::memory_order_relaxed);
        wanted_seconds.store(std::clamp(settings.seconds, 0.1f, 20.0f), std::memory_order_relaxed);
        wanted_size.store(std::clamp(settings.size, 0.0f, 1.0f), std::memory_order_relaxed);
        wanted_brightness.store(std::clamp(settings.brightness, 0.0f, 1.0f), std::memory_order_relaxed);
    }
} // namespace star::audio
