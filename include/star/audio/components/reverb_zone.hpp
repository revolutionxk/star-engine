#pragma once

#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct ReverbZone {
        Vector3 size{10.0f, 4.0f, 10.0f};
        bool is_everywhere{false};
        f32 fade{1.5f};
        f32 volume{0.5f};
        f32 seconds{1.6f};
        f32 room{0.45f};
        f32 brightness{0.6f};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::ReverbZone> {
        using Zone = components::ReverbZone;
        static constexpr std::string_view name = "ReverbZone";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("is_everywhere", "Everywhere", &Zone::is_everywhere) |
                attr::Tooltip{"For the whole scene. Smaller zones inside it win"},
            field("size", "Size", &Zone::size) | attr::Speed{0.05f} | attr::Range{0.0f, 10000.0f} |
                attr::Tooltip{"Meters, standing on the entity. It is heard while the camera is inside"},
            field("fade", "Fade", &Zone::fade) | attr::Speed{0.05f} | attr::Range{0.0f, 1000.0f} |
                attr::Tooltip{"Meters around it where it comes in little by little"},
            field("volume", "Volume", &Zone::volume) | attr::Speed{0.01f} | attr::Range{0.0f, 2.0f},
            field("seconds", "Lasts", &Zone::seconds) | attr::Speed{0.05f} | attr::Range{0.1f, 20.0f} |
                attr::Tooltip{"Seconds until the echo of a clap is gone. A room has 0.5 and a cathedral has 6"},
            field("room", "Room", &Zone::room) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How far the walls sound, from a closet to a cave"},
            field("brightness", "Brightness", &Zone::brightness) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"Curtains and earth are dark, tiles and metal are bright"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::ReverbZone);
