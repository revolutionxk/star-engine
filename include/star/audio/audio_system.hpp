#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <unordered_map>
#include <vector>

#include "star/audio/audio_engine.hpp"
#include "star/ecs/entity.hpp"

namespace star::components {
    struct SoundSource;
} // namespace star::components

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::audio {
    struct PlayRequest {
        f32 volume{1.0f};
        f32 pitch{1.0f};
        f32 fade_in{0.0f};
        std::optional<Vector3> position;
        ecs::Entity followed;
    };

    using SoundBlocker =
        std::function<bool(const Vector3& from, const Vector3& to, const ecs::Entity& ear, u64 emitter)>;

    class AudioSystem {
      public:
        explicit AudioSystem(const Output output = Output::Speakers) : m_output(output) {}

        void begin();
        void update(ecs::World& world, const resources::ResourceManager& resources, f32 delta_time = 0.0f,
                    const SoundBlocker& is_blocked = {});
        void leave_scene();
        void end();
        void set_paused(bool is_paused);

        VoiceId play(Handle<resources::Sound> sound, const PlayRequest& request,
                     const resources::ResourceManager& resources);
        void restart(const ecs::Entity& source);
        [[nodiscard]] VoiceId voice_of(const ecs::Entity& source) const;

        void preview(Handle<resources::Sound> sound, const resources::ResourceManager& resources);
        void stop_preview();
        void update_preview();
        [[nodiscard]] bool is_previewing(Handle<resources::Sound> sound);

        [[nodiscard]] AudioEngine& engine();

      private:
        struct Take {
            Handle<resources::SoundClip> clip;
            f32 volume{1.0f};
            f32 pitch{1.0f};
        };

        struct PlayingSource {
            Handle<resources::Sound> sound;
            Take take;
            VoiceId voice;
            bool is_on{false};
            bool is_present{false};
        };

        struct Follower {
            VoiceId voice;
            ecs::Entity entity;
        };

        [[nodiscard]] Take next_take(Handle<resources::Sound> handle, const resources::Sound& sound);
        [[nodiscard]] f32 around_one(f32 change);
        [[nodiscard]] VoiceId start(const Take& take, const VoiceSettings& settings, f32 fade_in,
                                    const resources::ResourceManager& resources);
        void place_listener(const ecs::World& world);
        void choose_reverb(const ecs::World& world);
        void hide_behind_walls(f32 delta_time, const SoundBlocker& is_blocked);
        void update_sources(const ecs::World& world, const resources::ResourceManager& resources);
        void update_source(const ecs::Entity& entity, components::SoundSource& source,
                           const resources::ResourceManager& resources);
        void update_followers();

        Output m_output;
        std::unique_ptr<AudioEngine> m_engine;
        std::unordered_map<u64, PlayingSource> m_sources;
        std::vector<Follower> m_followers;
        ecs::Entity m_ear;
        Vector3 m_ear_place;
        ReverbSettings m_reverb;
        u32 m_turn{0};
        std::unordered_map<Handle<resources::Sound>, std::size_t> m_last_clips;
        std::mt19937 m_dice{std::random_device{}()};
        Handle<resources::Sound> m_previewed;
        VoiceId m_preview;
    };
} // namespace star::audio
