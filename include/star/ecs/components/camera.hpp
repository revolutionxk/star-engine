#pragma once
#include "star/ecs/component_registry.hpp"

namespace star::components {
    struct Camera {
        float fov_y = 45.0f;
        float near_plane = 0.1f;
        float far_plane = 1000.0f;
        float aspect_ratio = 16.0f / 9.0f;
        bool has_depth_of_field = false;
        float focus_distance = 4.0f;
        float aperture = 1.4f;
        float motion_blur = 0.0f;
    };

    struct PrimaryCamera {};
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Camera> {
        static constexpr std::string_view name = "Camera";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("fov_y", "Field of view", &components::Camera::fov_y) | attr::Speed{0.5f} | attr::Range{1.f, 179.f},
            field("near_plane", "Near plane", &components::Camera::near_plane) | attr::Speed{0.01f} |
                attr::Range{0.001f, 10.f},
            field("far_plane", "Far plane", &components::Camera::far_plane) | attr::Speed{1.f} |
                attr::Range{1.f, 100000.f},
            field("aspect_ratio", "Aspect ratio", &components::Camera::aspect_ratio) | attr::Speed{0.01f} |
                attr::Range{0.1f, 4.f},
            field("has_depth_of_field", "Depth of field", &components::Camera::has_depth_of_field) |
                attr::Group{"Lens"} | attr::Tooltip{"Blurs what is nearer or further than the focus. Seen in the game"},
            field("focus_distance", "Focus distance", &components::Camera::focus_distance) |
                attr::EnabledBy{"has_depth_of_field"} | attr::Speed{0.02f} | attr::Range{0.05f, 10000.f} |
                attr::Tooltip{"Meters to what is sharp"},
            field("aperture", "Aperture", &components::Camera::aperture) | attr::EnabledBy{"has_depth_of_field"} |
                attr::Speed{0.01f} | attr::Range{0.1f, 32.f} |
                attr::Tooltip{"The f-number of the lens. Lower blurs more, and so does a narrow field of view"},
            field("motion_blur", "Motion blur", &components::Camera::motion_blur) | attr::Speed{0.01f} |
                attr::Range{0.f, 2.f} | attr::Tooltip{"1 is the shutter of a film camera. Seen in the game"});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Camera);

namespace star {
    template<>
    struct reflection::TypeInfo<components::PrimaryCamera> {
        static constexpr std::string_view name = "PrimaryCamera";
        static constexpr bool is_component = true;
        static constexpr bool hidden = true;
        static constexpr auto fields = std::make_tuple();
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::PrimaryCamera, star::ecs::RegistrationFlags::Hidden);
