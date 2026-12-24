#include "star/audio/audio_engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include <miniaudio.h>

#include "reverb.hpp"
#include "star/core/logger.hpp"
#include "star/core/platform.hpp"
#include "voice_filter.hpp"

namespace star::audio {
    constexpr u32 SAMPLE_RATE = 48000;
    constexpr u32 CHANNELS = 2;
    constexpr u32 SMOOTHED_FRAMES = 480;
    constexpr std::size_t MOST_VOICES = 128;
    constexpr std::size_t MIXER_COUNT = static_cast<std::size_t>(Mixer::Count);
    constexpr f32 LONGEST_DECODED_CLIP = 4.0f;
    constexpr f32 LOWEST_PITCH = 0.01f;
    constexpr f32 HIGHEST_PITCH = 64.0f;
    constexpr f32 LOUDEST = 0.98f;
    constexpr f32 FASTEST = 150.0f;
    constexpr f32 SPEED_FOLLOWS = 12.0f;
    constexpr f32 FARTHEST_ECHO = 4.0f;
    constexpr f32 RECOVERY_PER_FRAME = 1.0f / (0.2f * SAMPLE_RATE);

    struct Clip {
        std::shared_ptr<const std::vector<u8>> file;
        std::vector<f32> samples;
        u32 channels{0};
        f32 seconds{0.0f};

        [[nodiscard]] bool is_readable() const noexcept {
            return channels > 0;
        }
    };

    struct Motion {
        Vector3 place;
        Vector3 velocity;
        bool has_place{false};

        void follow(const Vector3& now, const f32 delta_time) {
            if (has_place && delta_time > 0.0f) {
                const auto speed = (now - place) / delta_time;
                const bool has_jumped = !std::isfinite(speed.length()) || speed.length() > FASTEST;
                velocity = has_jumped ? Vector3{} : velocity.lerp(speed, std::min(delta_time * SPEED_FOLLOWS, 1.0f));
            }
            if (!has_place || delta_time > 0.0f)
                place = now;
            has_place = true;
        }
    };

    struct Voice {
        VoiceSettings settings;
        std::shared_ptr<const Clip> clip;
        ma_audio_buffer_ref samples{};
        ma_decoder decoder{};
        ma_sound sound{};
        VoiceFilter filter;
        Motion motion;
        Mixer mixer{Mixer::Master};
        u64 order{0};
        bool is_decoding{false};
        bool is_ready{false};
        bool is_paused{false};
        bool is_leaving{false};

        Voice() = default;
        Voice(const Voice&) = delete;
        Voice& operator=(const Voice&) = delete;

        ~Voice() {
            if (is_ready)
                ma_sound_uninit(&sound);
            filter.close();
            if (is_decoding)
                ma_decoder_uninit(&decoder);
        }

        [[nodiscard]] bool is_over() const {
            return ma_sound_at_end(&sound) || (is_leaving && !ma_sound_is_playing(&sound));
        }
    };

    struct VoiceSlot {
        std::unique_ptr<Voice> voice;
        u32 generation{1};
    };

#ifdef STAR_PLATFORM_IOS
    class PlayOnlyContext {
      public:
        PlayOnlyContext() {
            auto config = ma_context_config_init();
            config.coreaudio.sessionCategory = ma_ios_session_category_ambient;
            m_is_open = ma_context_init(nullptr, 0, &config, &m_context) == MA_SUCCESS;
        }

        ~PlayOnlyContext() {
            if (m_is_open)
                ma_context_uninit(&m_context);
        }

        PlayOnlyContext(const PlayOnlyContext&) = delete;
        PlayOnlyContext& operator=(const PlayOnlyContext&) = delete;

        [[nodiscard]] ma_context* get() {
            return m_is_open ? &m_context : nullptr;
        }

      private:
        ma_context m_context{};
        bool m_is_open{false};
    };
#endif

    struct AudioEngine::Impl {
#ifdef STAR_PLATFORM_IOS
        PlayOnlyContext context;
#endif
        ma_engine engine{};
        std::array<ma_sound_group, MIXER_COUNT> groups{};
        Reverb reverb;
        std::array<MixerSettings, MIXER_COUNT> mixers;
        std::array<VoiceSlot, MOST_VOICES> slots;
        std::unordered_map<const void*, std::shared_ptr<const Clip>> clips;
        Vector3 ear;
        Motion ear_motion;
        f32 limit{1.0f};
        u64 played{0};
        bool is_ready{false};
        bool is_awake{false};
        bool is_running{false};
        bool is_paused{false};

        explicit Impl(Output output);
        ~Impl();

        [[nodiscard]] std::shared_ptr<const Clip> clip_for(const resources::SoundClip& clip);
        [[nodiscard]] VoiceSlot& free_slot();
        [[nodiscard]] Voice* find(VoiceId id);
        [[nodiscard]] bool open(Voice& voice);
        void apply(Voice& voice, f32 delta_time);
        void leave(VoiceSlot& slot, f32 fade_out) const;
        void set_running(bool wants_to_run);
        [[nodiscard]] f32 volume_of(Mixer mixer) const;

        static void close(VoiceSlot& slot) {
            slot.voice.reset();
            ++slot.generation;
        }

        [[nodiscard]] ma_sound_group& group(const Mixer mixer) noexcept {
            return groups[static_cast<std::size_t>(mixer)];
        }
    };

    static ma_uint64 milliseconds(const f32 seconds) {
        return static_cast<ma_uint64>(std::max(seconds, 0.0f) * 1000.0f);
    }

    static ma_decoder_config decoder_config() {
        return ma_decoder_config_init(ma_format_f32, 0, SAMPLE_RATE);
    }

    static std::shared_ptr<const Clip> read_clip(const std::shared_ptr<const std::vector<u8>>& file) {
        auto clip = std::make_shared<Clip>(Clip{.file = file});
        const auto config = decoder_config();
        ma_decoder decoder;
        if (ma_decoder_init_memory(file->data(), file->size(), &config, &decoder) != MA_SUCCESS)
            return clip;

        ma_uint64 frames = 0;
        ma_decoder_get_length_in_pcm_frames(&decoder, &frames);
        clip->channels = decoder.outputChannels;
        clip->seconds = static_cast<f32>(frames) / SAMPLE_RATE;
        if (frames > 0 && clip->seconds <= LONGEST_DECODED_CLIP) {
            clip->samples.resize(frames * clip->channels);
            ma_decoder_read_pcm_frames(&decoder, clip->samples.data(), frames, &frames);
            clip->samples.resize(frames * clip->channels);
        }
        ma_decoder_uninit(&decoder);
        return clip;
    }

    static f32 loudness_at(const f32 distance, const VoiceSettings& settings) {
        const f32 radius = std::max(settings.radius, 0.001f);
        if (distance <= radius)
            return 1.0f;
        if (distance >= settings.distance)
            return 0.0f;
        const f32 way = (distance - radius) / (settings.distance - radius);
        const f32 fade = 1.0f - way * way;
        return radius / distance * fade * fade;
    }

    static void limit_peaks(void* user, float* frames, const ma_uint64 count) {
        auto& gain = *static_cast<f32*>(user);
        for (ma_uint64 i = 0; i < count; ++i) {
            auto* frame = frames + i * CHANNELS;
            const f32 peak = std::max(std::abs(frame[0]), std::abs(frame[1]));
            const f32 allowed = peak > LOUDEST ? LOUDEST / peak : 1.0f;
            gain = std::min(allowed, gain + RECOVERY_PER_FRAME);
            frame[0] *= gain;
            frame[1] *= gain;
        }
    }

    AudioEngine::Impl::Impl(const Output output) {
        auto config = ma_engine_config_init();
        config.channels = CHANNELS;
        config.sampleRate = SAMPLE_RATE;
        config.defaultVolumeSmoothTimeInPCMFrames = SMOOTHED_FRAMES;
        config.gainSmoothTimeInFrames = SMOOTHED_FRAMES;
        config.noAutoStart = MA_TRUE;
        config.noDevice = output == Output::Nowhere;
        config.onProcess = &limit_peaks;
        config.pProcessUserData = &limit;
#ifdef STAR_PLATFORM_IOS
        config.pContext = context.get();
#endif
        if (ma_engine_init(&config, &engine) != MA_SUCCESS) {
            STAR_LOG_ERROR(LogCategory::Audio, "The sound could not start, so nothing is heard");
            return;
        }
        is_ready = true;

        for (std::size_t i = 0; i < MIXER_COUNT; ++i) {
            auto group_config = ma_sound_group_config_init_2(&engine);
            group_config.flags = MA_SOUND_FLAG_NO_PITCH | MA_SOUND_FLAG_NO_SPATIALIZATION;
            group_config.pInitialAttachment = i > 0 ? &group(Mixer::Master) : nullptr;
            ma_sound_group_init_ex(&engine, &group_config, &groups[i]);
        }
        if (!reverb.open(engine, &group(Mixer::Master)))
            STAR_LOG_WARN(LogCategory::Audio, "The reverb could not start, so rooms have no echo");
        if (const auto* device = ma_engine_get_device(&engine); device && device->pContext->backend == ma_backend_null)
            STAR_LOG_WARN(LogCategory::Audio, "This machine has no sound device, so nothing is heard");
        else if (device)
            STAR_LOG_INFO(LogCategory::Audio, "The sound goes to {}", device->playback.name);
    }

    AudioEngine::Impl::~Impl() {
        if (!is_ready)
            return;
        ma_engine_stop(&engine);
        for (auto& slot : slots)
            slot.voice.reset();
        reverb.close();
        for (auto& used : groups | std::views::reverse)
            ma_sound_group_uninit(&used);
        ma_engine_uninit(&engine);
    }

    std::shared_ptr<const Clip> AudioEngine::Impl::clip_for(const resources::SoundClip& clip) {
        if (!clip.file)
            return std::make_shared<const Clip>();
        auto& known = clips[clip.file.get()];
        if (!known)
            known = read_clip(clip.file);
        return known;
    }

    VoiceSlot& AudioEngine::Impl::free_slot() {
        const auto rank = [](const VoiceSlot& slot) {
            return slot.voice ? std::tuple{1, slot.voice->settings.loops, slot.voice->order}
                              : std::tuple{0, false, u64{0}};
        };
        auto& slot = *std::ranges::min_element(slots, {}, rank);
        if (slot.voice)
            close(slot);
        return slot;
    }

    Voice* AudioEngine::Impl::find(const VoiceId id) {
        if (id.id >= slots.size() || slots[id.id].generation != id.generation)
            return nullptr;
        auto* voice = slots[id.id].voice.get();
        return voice && !voice->is_leaving ? voice : nullptr;
    }

    bool AudioEngine::Impl::open(Voice& voice) {
        const auto& clip = *voice.clip;
        ma_data_source* source = &voice.samples;
        if (clip.samples.empty()) {
            const auto config = decoder_config();
            voice.is_decoding =
                ma_decoder_init_memory(clip.file->data(), clip.file->size(), &config, &voice.decoder) == MA_SUCCESS;
            if (!voice.is_decoding)
                return false;
            source = &voice.decoder;
        } else {
            ma_audio_buffer_ref_init(ma_format_f32, clip.channels, clip.samples.data(),
                                     clip.samples.size() / clip.channels, &voice.samples);
            voice.samples.sampleRate = SAMPLE_RATE;
        }

        voice.mixer = voice.settings.mixer;
        if (!voice.filter.open(engine))
            return false;
        ma_node_attach_output_bus(&voice.filter, VoiceFilter::DRY, &group(voice.mixer), 0);
        ma_node_attach_output_bus(&voice.filter, VoiceFilter::WET, &reverb, 0);
        auto config = ma_sound_config_init_2(&engine);
        config.pDataSource = source;
        config.pInitialAttachment = &voice.filter;
        voice.is_ready = ma_sound_init_ex(&engine, &config, &voice.sound) == MA_SUCCESS;
        if (voice.is_ready)
            ma_sound_set_rolloff(&voice.sound, 0.0f);
        return voice.is_ready;
    }

    f32 AudioEngine::Impl::volume_of(const Mixer mixer) const {
        const auto& [volume, is_muted] = mixers[static_cast<std::size_t>(mixer)];
        return is_muted || !std::isfinite(volume) ? 0.0f : std::max(volume, 0.0f);
    }

    void AudioEngine::Impl::apply(Voice& voice, const f32 delta_time) {
        const auto& settings = voice.settings;
        auto* sound = &voice.sound;
        f32 volume = std::max(settings.volume, 0.0f);
        f32 sent = 0.0f;
        if (const f32 away = settings.position.distance_to(ear); settings.is_placed && std::isfinite(away)) {
            const f32 loudness = loudness_at(away, settings);
            volume *= loudness;
            sent = settings.reverb * std::min(1.0f / std::sqrt(std::max(loudness, 1e-4f)), FARTHEST_ECHO) *
                   volume_of(voice.mixer);
            voice.motion.follow(settings.position, delta_time);
            const auto& speed = voice.motion.velocity;
            ma_sound_set_velocity(sound, speed.x, speed.y, speed.z);
            ma_sound_set_doppler_factor(sound, std::clamp(settings.doppler, 0.0f, 10.0f));
            ma_sound_set_position(sound, settings.position.x, settings.position.y, settings.position.z);
            ma_sound_set_directional_attenuation_factor(sound,
                                                        std::min(away / std::max(settings.radius, 0.001f), 1.0f));
        }
        voice.filter.shape(settings.is_placed ? std::max(settings.behind_walls, 0.0f) * settings.walls : 0.0f, sent);
        ma_sound_set_spatialization_enabled(sound, settings.is_placed);
        ma_sound_set_volume(sound, std::isfinite(volume) ? volume : 0.0f);
        ma_sound_set_pitch(
            sound, std::isfinite(settings.pitch) ? std::clamp(settings.pitch, LOWEST_PITCH, HIGHEST_PITCH) : 1.0f);
        ma_sound_set_looping(sound, settings.loops);
        if (voice.mixer != settings.mixer && settings.mixer < Mixer::Count) {
            voice.mixer = settings.mixer;
            ma_node_attach_output_bus(&voice.filter, VoiceFilter::DRY, &group(voice.mixer), 0);
        }
        if (std::exchange(voice.is_paused, settings.is_paused) != settings.is_paused) {
            if (settings.is_paused)
                ma_sound_stop(sound);
            else
                ma_sound_start(sound);
        }
    }

    void AudioEngine::Impl::leave(VoiceSlot& slot, const f32 fade_out) const {
        auto& voice = *slot.voice;
        if (voice.is_paused || is_paused || !is_running)
            return close(slot);
        voice.is_leaving = true;
        ma_sound_stop_with_fade_in_milliseconds(&voice.sound, milliseconds(fade_out));
    }

    void AudioEngine::Impl::set_running(const bool wants_to_run) {
        if (std::exchange(is_running, wants_to_run) == wants_to_run)
            return;
        if (wants_to_run)
            ma_engine_start(&engine);
        else
            ma_engine_stop(&engine);
    }

    AudioEngine::AudioEngine(const Output output) : m_impl(std::make_unique<Impl>(output)) {}

    AudioEngine::~AudioEngine() = default;

    VoiceId AudioEngine::play(const resources::SoundClip& clip, const VoiceSettings& settings, const f32 fade_in) {
        if (!can_read(clip))
            return {};
        auto voice = std::make_unique<Voice>();
        voice->settings = settings;
        voice->clip = m_impl->clip_for(clip);
        voice->is_paused = settings.is_paused;
        voice->order = m_impl->played++;
        if (!m_impl->open(*voice))
            return {};

        m_impl->apply(*voice, 0.0f);
        if (fade_in > 0.0f)
            ma_sound_set_fade_in_milliseconds(&voice->sound, 0.0f, 1.0f, milliseconds(fade_in));
        if (!settings.is_paused)
            ma_sound_start(&voice->sound);
        m_impl->set_running(true);
        auto& slot = m_impl->free_slot();
        slot.voice = std::move(voice);
        return {static_cast<u32>(&slot - m_impl->slots.data()), slot.generation};
    }

    void AudioEngine::stop(const VoiceId voice, const f32 fade_out) {
        if (m_impl->find(voice))
            m_impl->leave(m_impl->slots[voice.id], fade_out);
    }

    void AudioEngine::stop_all(const bool keeps_what_outlives_scene, const f32 fade_out) {
        for (auto& slot : m_impl->slots)
            if (slot.voice && !slot.voice->is_leaving &&
                !(keeps_what_outlives_scene && slot.voice->settings.outlives_scene))
                m_impl->leave(slot, fade_out);
    }

    VoiceSettings* AudioEngine::settings_of(const VoiceId voice) {
        auto* found = m_impl->find(voice);
        return found ? &found->settings : nullptr;
    }

    void AudioEngine::each_voice(const std::function<void(VoiceSettings&)>& visit) {
        for (auto& slot : m_impl->slots)
            if (slot.voice && !slot.voice->is_leaving)
                visit(slot.voice->settings);
    }

    MixerSettings& AudioEngine::settings_of(const Mixer mixer) {
        return m_impl->mixers[std::min(static_cast<std::size_t>(mixer), MIXER_COUNT - 1)];
    }

    f32 AudioEngine::time_of(const VoiceId voice) const {
        f32 seconds = 0.0f;
        if (const auto* found = m_impl->find(voice))
            ma_sound_get_cursor_in_seconds(&found->sound, &seconds);
        return seconds;
    }

    void AudioEngine::set_time(const VoiceId voice, const f32 seconds) {
        if (auto* found = m_impl->find(voice); found && std::isfinite(seconds))
            ma_sound_seek_to_second(&found->sound, std::clamp(seconds, 0.0f, found->clip->seconds));
    }

    f32 AudioEngine::length_of(const resources::SoundClip& clip) {
        return m_impl->clip_for(clip)->seconds;
    }

    bool AudioEngine::can_read(const resources::SoundClip& clip) {
        return m_impl->is_ready && m_impl->clip_for(clip)->is_readable();
    }

    void AudioEngine::listen_from(const Vector3& position, const Quaternion& rotation) {
        if (!m_impl->is_ready)
            return;
        const auto forward = rotation * Vector3::forward();
        const auto up = rotation * Vector3::up();
        m_impl->ear = position;
        ma_engine_listener_set_position(&m_impl->engine, 0, position.x, position.y, position.z);
        ma_engine_listener_set_direction(&m_impl->engine, 0, forward.x, forward.y, forward.z);
        ma_engine_listener_set_world_up(&m_impl->engine, 0, up.x, up.y, up.z);
    }

    void AudioEngine::use_reverb(const ReverbSettings& settings) {
        m_impl->reverb.shape(settings);
    }

    void AudioEngine::stay_awake(const bool is_awake) {
        m_impl->is_awake = is_awake;
        if (m_impl->is_ready && is_awake)
            m_impl->set_running(true);
    }

    void AudioEngine::set_paused(const bool is_paused) {
        if (!m_impl->is_ready || std::exchange(m_impl->is_paused, is_paused) == is_paused)
            return;
        if (is_paused)
            ma_sound_group_stop(&m_impl->group(Mixer::Master));
        else
            ma_sound_group_start(&m_impl->group(Mixer::Master));
    }

    void AudioEngine::set_heard(const bool is_heard) {
        if (m_impl->is_ready)
            ma_engine_set_volume(&m_impl->engine, is_heard ? 1.0f : 0.0f);
    }

    void AudioEngine::update(const f32 delta_time) {
        if (!m_impl->is_ready)
            return;
        auto& ear = m_impl->ear_motion;
        ear.follow(m_impl->ear, delta_time);
        ma_engine_listener_set_velocity(&m_impl->engine, 0, ear.velocity.x, ear.velocity.y, ear.velocity.z);
        bool is_heard = false;
        for (auto& slot : m_impl->slots) {
            if (!slot.voice)
                continue;
            if (slot.voice->is_over()) {
                Impl::close(slot);
                continue;
            }
            is_heard = true;
            if (!slot.voice->is_leaving)
                m_impl->apply(*slot.voice, delta_time);
        }
        for (std::size_t i = 0; i < MIXER_COUNT; ++i)
            ma_sound_group_set_volume(&m_impl->groups[i], m_impl->volume_of(static_cast<Mixer>(i)));
        if (!is_heard && !m_impl->is_awake)
            m_impl->set_running(false);
    }

    void AudioEngine::render(const std::span<f32> stereo) {
        if (m_impl->is_ready)
            ma_engine_read_pcm_frames(&m_impl->engine, stereo.data(), stereo.size() / CHANNELS, nullptr);
    }

    void AudioEngine::forget_unused_clips() {
        std::erase_if(m_impl->clips, [](const auto& known) {
            const auto& clip = known.second;
            return clip.use_count() == 1 && clip->file.use_count() == 1;
        });
    }
} // namespace star::audio
