#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/reflection/reflect.hpp"
#include "star/core/types.hpp"

namespace star::resources {
    enum class Mixer : u8 {
        Master,
        Music,
        Effects,
        Voice,
        Interface,
        Count
    };

    struct SoundClip {
        std::shared_ptr<const std::vector<u8>> file;
    };

    struct Sound {
        std::vector<Handle<SoundClip>> clips;
        f32 volume{1.0f};
        f32 volume_change{0.0f};
        f32 pitch{1.0f};
        f32 pitch_change{0.0f};
        bool is_3d{true};
        f32 radius{1.0f};
        f32 distance{40.0f};
        f32 doppler{1.0f};
        f32 walls{1.0f};
        f32 reverb{1.0f};
        Mixer mixer{Mixer::Effects};
        bool is_plain_file{false};
    };

    inline constexpr std::array<std::string_view, 4> SOUND_FILES{".wav", ".ogg", ".mp3", ".flac"};

    [[nodiscard]] bool is_sound_file(std::string_view name);
    [[nodiscard]] bool is_sound(std::string_view name);
} // namespace star::resources

namespace star {
    template<>
    struct reflection::TypeInfo<resources::Sound> {
        using Sound = resources::Sound;
        static constexpr std::string_view name = "Sound";
        static constexpr auto fields = std::make_tuple(
            field("volume", "Volume", &Sound::volume) | attr::Speed{0.01f} | attr::Range{0.0f, 4.0f},
            field("volume_change", "Volume change", &Sound::volume_change) | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f} | attr::Tooltip{"How much louder or quieter each play can be, at random"},
            field("pitch", "Pitch", &Sound::pitch) | attr::Speed{0.01f} | attr::Range{0.05f, 8.0f} |
                attr::Tooltip{"2 is one octave higher and twice as fast"},
            field("pitch_change", "Pitch change", &Sound::pitch_change) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much higher or lower each play can be, at random"},
            field("mixer", "Mixer", &Sound::mixer) |
                attr::EnumOptions("Master", "Music", "Effects", "Voice", "Interface") |
                attr::Tooltip{"The volume that it obeys, besides its own"},
            field("is_3d", "Is 3D", &Sound::is_3d) |
                attr::Tooltip{"It comes from a place in the world. Turn it off for music and menus"},
            field("radius", "Radius", &Sound::radius) | attr::Speed{0.05f} | attr::Range{0.01f, 1000.0f} |
                attr::EnabledBy{"is_3d"} | attr::Tooltip{"In meters. It has its full volume inside it"},
            field("distance", "Distance", &Sound::distance) | attr::Speed{0.5f} | attr::Range{0.1f, 10000.0f} |
                attr::EnabledBy{"is_3d"} | attr::Tooltip{"In meters. Nobody hears it from farther than this"},
            field("doppler", "Doppler", &Sound::doppler) | attr::Speed{0.01f} | attr::Range{0.0f, 10.0f} |
                attr::EnabledBy{"is_3d"} |
                attr::Tooltip{"Higher as it comes and lower as it goes away. 1 is what happens in the world"},
            field("walls", "Muffled by walls", &Sound::walls) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::EnabledBy{"is_3d"} | attr::Tooltip{"How much of it is lost behind what collides"},
            field("reverb", "Reverb", &Sound::reverb) | attr::Speed{0.01f} | attr::Range{0.0f, 4.0f} |
                attr::EnabledBy{"is_3d"} | attr::Tooltip{"How much of it the reverb zones hear"});
    };
} // namespace star
