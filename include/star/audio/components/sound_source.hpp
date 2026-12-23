#pragma once

#include "star/core/handle.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/resources/sound/sound.hpp"

namespace star::components {
    struct SoundSource {
        Handle<resources::Sound> sound{};
        f32 volume{1.0f};
        f32 pitch{1.0f};
        f32 radius{1.0f};
        f32 distance{40.0f};
        f32 doppler{1.0f};
        f32 walls{1.0f};
        f32 reverb{1.0f};
        resources::Mixer mixer{resources::Mixer::Effects};
        bool is_playing{true};
        bool loops{false};
        bool is_3d{true};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::SoundSource> {
        using Source = components::SoundSource;
        static constexpr std::string_view name = "SoundSource";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("is_playing", "Playing", &Source::is_playing) |
                attr::Tooltip{"It starts with the game when this is on"},
            field("loops", "Loop", &Source::loops),
            field("volume", "Volume", &Source::volume) | attr::Speed{0.01f} | attr::Range{0.0f, 4.0f},
            field("pitch", "Pitch", &Source::pitch) | attr::Speed{0.01f} | attr::Range{0.05f, 8.0f} |
                attr::Tooltip{"2 is one octave higher and twice as fast"},
            field("mixer", "Mixer", &Source::mixer) |
                attr::EnumOptions("Master", "Music", "Effects", "Voice", "Interface") |
                attr::Tooltip{"The volume that it obeys, besides its own"},
            field("is_3d", "Is 3D", &Source::is_3d) |
                attr::Tooltip{"It comes from where the entity is. Turn it off for music"},
            field("radius", "Radius", &Source::radius) | attr::Speed{0.05f} | attr::Range{0.01f, 1000.0f} |
                attr::Tooltip{"In meters. It has its full volume inside it"},
            field("distance", "Distance", &Source::distance) | attr::Speed{0.5f} | attr::Range{0.1f, 10000.0f} |
                attr::Tooltip{"In meters. Nobody hears it from farther than this"},
            field("doppler", "Doppler", &Source::doppler) | attr::Speed{0.01f} | attr::Range{0.0f, 10.0f} |
                attr::EnabledBy{"is_3d"} |
                attr::Tooltip{"Higher as it comes and lower as it goes away. 1 is what happens in the world"},
            field("walls", "Muffled by walls", &Source::walls) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::EnabledBy{"is_3d"} | attr::Tooltip{"How much of it is lost behind what collides"},
            field("reverb", "Reverb", &Source::reverb) | attr::Speed{0.01f} | attr::Range{0.0f, 4.0f} |
                attr::EnabledBy{"is_3d"} | attr::Tooltip{"How much of it the reverb zones hear"});
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const SoundSource& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, SoundSource& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::SoundSource);
