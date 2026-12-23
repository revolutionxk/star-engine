#include "star/audio/audio_system.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>

#include "star/audio/components/reverb_zone.hpp"
#include "star/audio/components/sound_listener.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::audio {
    constexpr f32 AROUND_A_CORNER = 1.4f;
    constexpr f32 HALF_HIDDEN = 0.45f;
    constexpr f32 HIDES_IN_SECONDS = 0.12f;
    constexpr u32 TURNS = 3;
    constexpr f32 NOT_KNOWN = -1.0f;

    static VoiceSettings settings_from(const resources::Sound& sound) {
        return {.volume = sound.volume,
                .pitch = sound.pitch,
                .radius = sound.radius,
                .distance = sound.distance,
                .doppler = sound.doppler,
                .walls = sound.walls,
                .reverb = sound.reverb,
                .mixer = sound.mixer,
                .is_placed = sound.is_3d};
    }

    static VoiceSettings settings_from(const resources::Sound& sound, const components::SoundSource& source) {
        auto settings = settings_from(sound);
        if (sound.is_plain_file) {
            settings.radius = source.radius;
            settings.distance = source.distance;
            settings.doppler = source.doppler;
            settings.walls = source.walls;
            settings.reverb = source.reverb;
            settings.mixer = source.mixer;
            settings.is_placed = source.is_3d;
        }
        settings.volume *= source.volume;
        settings.pitch *= source.pitch;
        settings.loops = source.loops;
        return settings;
    }

    AudioEngine& AudioSystem::engine() {
        if (!m_engine)
            m_engine = std::make_unique<AudioEngine>(m_output);
        return *m_engine;
    }

    void AudioSystem::begin() {
        engine().stay_awake(true);
    }

    void AudioSystem::leave_scene() {
        m_sources.clear();
        m_followers.clear();
        engine().stop_all(true);
    }

    void AudioSystem::end() {
        if (!m_engine)
            return;
        m_sources.clear();
        m_followers.clear();
        m_last_clips.clear();
        m_engine->set_paused(false);
        m_engine->stop_all(false);
        m_engine->stay_awake(false);
        for (u8 mixer = 0; mixer < static_cast<u8>(Mixer::Count); ++mixer)
            m_engine->settings_of(static_cast<Mixer>(mixer)) = {};
        m_engine->update();
        m_engine->forget_unused_clips();
    }

    void AudioSystem::set_paused(const bool is_paused) {
        if (m_engine)
            m_engine->set_paused(is_paused);
    }

    f32 AudioSystem::around_one(const f32 change) {
        return 1.0f + std::uniform_real_distribution{-1.0f, 1.0f}(m_dice)*std::clamp(change, 0.0f, 1.0f);
    }

    AudioSystem::Take AudioSystem::next_take(const Handle<resources::Sound> handle, const resources::Sound& sound) {
        if (sound.clips.empty())
            return {};
        const auto count = sound.clips.size();
        auto next = std::uniform_int_distribution<std::size_t>{0, count - 1}(m_dice);
        auto [last, is_new] = m_last_clips.try_emplace(handle, next);
        if (!is_new && next == last->second)
            next = (next + 1) % count;
        last->second = next;
        return {sound.clips[next], around_one(sound.volume_change), around_one(sound.pitch_change)};
    }

    VoiceId AudioSystem::start(const Take& take, const VoiceSettings& settings, const f32 fade_in,
                               const resources::ResourceManager& resources) {
        const auto* clip = resources.get(take.clip);
        if (!clip || !clip->file)
            return {};
        if (!engine().can_read(*clip)) {
            STAR_LOG_WARN(LogCategory::Audio, "{} can't be played, it is not a sound that the engine reads",
                          resources.id_of(take.clip).name);
            return {};
        }
        return engine().play(*clip, settings, fade_in);
    }

    VoiceId AudioSystem::play(const Handle<resources::Sound> handle, const PlayRequest& request,
                              const resources::ResourceManager& resources) {
        const auto* sound = resources.get(handle);
        if (!sound)
            return {};
        const auto take = next_take(handle, *sound);
        auto settings = settings_from(*sound);
        settings.volume *= request.volume * take.volume;
        settings.pitch *= request.pitch * take.pitch;
        const bool follows = request.followed.is_valid();
        settings.is_placed &= follows || request.position.has_value();
        settings.position = follows ? ecs::world_position(request.followed) : request.position.value_or(Vector3{});
        settings.emitter = follows ? request.followed.id() : 0;
        settings.behind_walls = NOT_KNOWN;
        const auto voice = start(take, settings, request.fade_in, resources);
        if (follows && voice.is_valid())
            m_followers.push_back({voice, request.followed});
        return voice;
    }

    void AudioSystem::restart(const ecs::Entity& entity) {
        auto* source = entity.is_valid() ? entity.get_mut<components::SoundSource>() : nullptr;
        if (!source)
            return;
        source->is_playing = true;
        if (const auto it = m_sources.find(entity.id()); it != m_sources.end())
            it->second.is_on = false;
    }

    VoiceId AudioSystem::voice_of(const ecs::Entity& entity) const {
        const auto it = m_sources.find(entity.id());
        return it != m_sources.end() ? it->second.voice : VoiceId{};
    }

    void AudioSystem::update(ecs::World& world, const resources::ResourceManager& resources, const f32 delta_time,
                             const SoundBlocker& is_blocked) {
        place_listener(world);
        choose_reverb(world);
        update_sources(world, resources);
        update_followers();
        hide_behind_walls(delta_time, is_blocked);
        engine().update(delta_time);
    }

    void AudioSystem::choose_reverb(const ecs::World& world) {
        struct Heard {
            const components::ReverbZone* zone;
            f32 share;
            f32 size;
        };

        std::vector<Heard> zones;
        world.each<const components::ReverbZone, const components::Transform>(
            [&](const ecs::Entity& entity, const components::ReverbZone& zone, const auto&) {
                const auto middle = ecs::world_position(entity) + Vector3::up() * (zone.size.y * 0.5f);
                const auto away = m_ear_place - middle;
                const Vector3 outside{std::max(std::abs(away.x) - zone.size.x * 0.5f, 0.0f),
                                      std::max(std::abs(away.y) - zone.size.y * 0.5f, 0.0f),
                                      std::max(std::abs(away.z) - zone.size.z * 0.5f, 0.0f)};
                const f32 share =
                    zone.is_everywhere ? 1.0f : 1.0f - std::min(outside.length() / std::max(zone.fade, 0.01f), 1.0f);
                const f32 size =
                    zone.is_everywhere ? std::numeric_limits<f32>::max() : zone.size.x * zone.size.y * zone.size.z;
                if (share > 0.0f)
                    zones.push_back({&zone, share, size});
            });
        std::ranges::sort(zones, std::ranges::greater{}, &Heard::size);

        ReverbSettings reverb;
        for (bool is_first = true; const auto& [zone, share, size] : zones) {
            const f32 shape = std::exchange(is_first, false) ? 1.0f : share;
            reverb = {.volume = std::lerp(reverb.volume, zone->volume, share),
                      .seconds = std::lerp(reverb.seconds, zone->seconds, shape),
                      .size = std::lerp(reverb.size, zone->room, shape),
                      .brightness = std::lerp(reverb.brightness, zone->brightness, shape)};
        }
        m_reverb = zones.empty() ? ReverbSettings{0.0f, m_reverb.seconds, m_reverb.size, m_reverb.brightness} : reverb;
        engine().use_reverb(m_reverb);
    }

    void AudioSystem::hide_behind_walls(const f32 delta_time, const SoundBlocker& is_blocked) {
        if (!is_blocked)
            return;
        u32 index = m_turn++;
        engine().each_voice([&](VoiceSettings& voice) {
            const bool is_new = voice.behind_walls < 0.0f;
            if (!voice.is_placed || voice.walls <= 0.0f) {
                voice.behind_walls = 0.0f;
                return;
            }
            if (index++ % TURNS != 0 && !is_new)
                return;
            const auto between = [&](const Vector3& from, const Vector3& to) {
                return is_blocked(from, to, m_ear, voice.emitter);
            };
            f32 hidden = 0.0f;
            const auto way = voice.position - m_ear_place;
            if (const f32 away = way.length(); away < voice.distance && between(m_ear_place, voice.position)) {
                const auto side = Vector3{-way.z, 0.0f, way.x}.normalized() * AROUND_A_CORNER;
                const auto goes_around = [&](const Vector3& offset) {
                    const auto corner = m_ear_place + way * 0.5f + offset;
                    return !between(m_ear_place, corner) && !between(corner, voice.position);
                };
                const bool is_around =
                    std::ranges::any_of(std::array{side, -side, Vector3::up() * AROUND_A_CORNER}, goes_around);
                hidden = is_around ? HALF_HIDDEN : 1.0f;
            }
            const f32 share = is_new ? 1.0f : std::min(delta_time * TURNS / HIDES_IN_SECONDS, 1.0f);
            voice.behind_walls = std::lerp(std::max(voice.behind_walls, 0.0f), hidden, share);
        });
    }

    void AudioSystem::place_listener(const ecs::World& world) {
        ecs::Entity camera;
        world.each<const components::PrimaryCamera, const components::Transform>(
            [&camera](const ecs::Entity& entity, const auto&...) {
                if (!camera.is_valid())
                    camera = entity;
            });
        auto ear = camera;
        bool turns_with_camera = true;
        world.each<const components::SoundListener, const components::Transform>(
            [&](const ecs::Entity& entity, const components::SoundListener& listener, const auto&) {
                if (ear != camera)
                    return;
                ear = entity;
                turns_with_camera = listener.turns_with_camera;
            });
        m_ear = ear;
        if (!ear.is_valid())
            return;
        m_ear_place = ecs::world_position(ear);
        engine().listen_from(m_ear_place, ecs::world_rotation(turns_with_camera && camera.is_valid() ? camera : ear));
    }

    void AudioSystem::update_sources(const ecs::World& world, const resources::ResourceManager& resources) {
        for (auto& playing : m_sources | std::views::values)
            playing.is_present = false;
        world.each<components::SoundSource>([&](const ecs::Entity& entity, components::SoundSource& source) {
            update_source(entity, source, resources);
        });
        std::erase_if(m_sources, [this](const auto& item) {
            const auto& playing = item.second;
            if (!playing.is_present)
                engine().stop(playing.voice);
            return !playing.is_present;
        });
    }

    void AudioSystem::update_source(const ecs::Entity& entity, components::SoundSource& source,
                                    const resources::ResourceManager& resources) {
        auto& playing = m_sources[entity.id()];
        playing.is_present = true;
        const auto* sound = resources.get(source.sound);
        const bool is_same = std::exchange(playing.sound, source.sound) == source.sound;
        const bool was_on = std::exchange(playing.is_on, source.is_playing && sound) && is_same;
        if (!playing.is_on || !was_on)
            engine().stop(playing.voice);
        if (!playing.is_on)
            return;

        if (!was_on)
            playing.take = next_take(source.sound, *sound);
        auto settings = settings_from(*sound, source);
        settings.volume *= playing.take.volume;
        settings.pitch *= playing.take.pitch;
        settings.position = ecs::world_position(entity);
        settings.emitter = entity.id();
        settings.behind_walls = NOT_KNOWN;
        if (!was_on) {
            playing.voice = start(playing.take, settings, 0.0f, resources);
        } else if (auto* live = engine().settings_of(playing.voice)) {
            settings.is_paused = live->is_paused;
            settings.outlives_scene = live->outlives_scene;
            settings.behind_walls = live->behind_walls;
            *live = settings;
        } else {
            source.is_playing = false;
        }
    }

    void AudioSystem::update_followers() {
        std::erase_if(m_followers, [this](const Follower& follower) {
            auto* settings = engine().settings_of(follower.voice);
            if (!settings)
                return true;
            if (follower.entity.is_valid()) {
                settings->position = ecs::world_position(follower.entity);
                return false;
            }
            if (settings->loops)
                engine().stop(follower.voice);
            return true;
        });
    }

    void AudioSystem::preview(const Handle<resources::Sound> handle, const resources::ResourceManager& resources) {
        stop_preview();
        m_previewed = handle;
        m_preview = play(handle, {}, resources);
    }

    void AudioSystem::stop_preview() {
        if (m_engine)
            m_engine->stop(m_preview);
    }

    void AudioSystem::update_preview() {
        if (m_engine)
            m_engine->update();
    }

    bool AudioSystem::is_previewing(const Handle<resources::Sound> handle) {
        return m_engine && handle == m_previewed && m_engine->settings_of(m_preview);
    }
} // namespace star::audio
