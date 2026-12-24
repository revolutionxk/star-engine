#pragma once

#include <functional>
#include <memory>
#include <span>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/resources/sound/sound.hpp"

namespace star::audio {
    using resources::Mixer;

    struct Voice;
    using VoiceId = Handle<Voice>;

    struct VoiceSettings {
        Vector3 position;
        f32 volume{1.0f};
        f32 pitch{1.0f};
        f32 radius{1.0f};
        f32 distance{40.0f};
        f32 doppler{1.0f};
        f32 walls{1.0f};
        f32 reverb{1.0f};
        Mixer mixer{Mixer::Effects};
        bool is_placed{false};
        bool loops{false};
        bool is_paused{false};
        bool outlives_scene{false};
        f32 behind_walls{0.0f};
        u64 emitter{0};
    };

    struct ReverbSettings {
        f32 volume{0.0f};
        f32 seconds{1.5f};
        f32 size{0.5f};
        f32 brightness{0.5f};
    };

    struct MixerSettings {
        f32 volume{1.0f};
        bool is_muted{false};
    };

    enum class Output : u8 {
        Speakers,
        Nowhere
    };

    class AudioEngine {
      public:
        static constexpr f32 SOFT_STOP = 0.02f;

        explicit AudioEngine(Output output = Output::Speakers);
        ~AudioEngine();

        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;

        [[nodiscard]] VoiceId play(const resources::SoundClip& clip, const VoiceSettings& settings, f32 fade_in = 0.0f);
        void stop(VoiceId voice, f32 fade_out = SOFT_STOP);
        void stop_all(bool keeps_what_outlives_scene, f32 fade_out = SOFT_STOP);

        [[nodiscard]] VoiceSettings* settings_of(VoiceId voice);
        void each_voice(const std::function<void(VoiceSettings&)>& visit);
        [[nodiscard]] MixerSettings& settings_of(Mixer mixer);
        [[nodiscard]] f32 time_of(VoiceId voice) const;
        void set_time(VoiceId voice, f32 seconds);
        [[nodiscard]] f32 length_of(const resources::SoundClip& clip);
        [[nodiscard]] bool can_read(const resources::SoundClip& clip);

        void listen_from(const Vector3& position, const Quaternion& rotation);
        void use_reverb(const ReverbSettings& settings);
        void stay_awake(bool is_awake);
        void set_paused(bool is_paused);
        void set_heard(bool is_heard);
        void update(f32 delta_time = 0.0f);
        void render(std::span<f32> stereo);
        void forget_unused_clips();

      private:
        struct Impl;

        std::unique_ptr<Impl> m_impl;
    };
} // namespace star::audio
