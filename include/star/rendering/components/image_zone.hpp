#pragma once

#include "star/core/handle.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Texture;
} // namespace star::resources

namespace star::components {
    struct ImageZone {
        Vector3 size{10.0f, 4.0f, 10.0f};
        bool is_everywhere{false};
        f32 fade{2.0f};
        i32 order{0};
        f32 exposure{1.0f};
        f32 bloom{1.0f};
        f32 temperature{0.0f};
        f32 tint{0.0f};
        f32 contrast{1.0f};
        f32 saturation{1.0f};
        f32 vignette{0.0f};
        Handle<resources::Texture> color_table{};
        f32 color_table_strength{1.0f};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::ImageZone> {
        using Zone = components::ImageZone;
        static constexpr std::string_view name = "ImageZone";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("is_everywhere", "Everywhere", &Zone::is_everywhere) |
                attr::Tooltip{"For the whole scene, such as a script that turns the image gray"},
            field("size", "Size", &Zone::size) | attr::Speed{0.05f} | attr::Range{0.0f, 10000.0f} |
                attr::Tooltip{"Meters, standing on the entity. It is seen while the camera is inside"},
            field("fade", "Fade", &Zone::fade) | attr::Speed{0.05f} | attr::Range{0.0f, 1000.0f} |
                attr::Tooltip{"Meters around it where it comes in little by little"},
            field("order", "Order", &Zone::order) | attr::Speed{0.05f} |
                attr::Tooltip{"Higher ones go on top of the lower ones"},

            field("exposure", "Exposure", &Zone::exposure) | attr::Group{"On top of the image of the scene"} |
                attr::Speed{0.01f} | attr::Range{0.0f, 16.0f},
            field("bloom", "Bloom", &Zone::bloom) | attr::Speed{0.01f} | attr::Range{0.0f, 8.0f},
            field("temperature", "Temperature", &Zone::temperature) | attr::Speed{0.01f} | attr::Range{-1.0f, 1.0f},
            field("tint", "Tint", &Zone::tint) | attr::Speed{0.01f} | attr::Range{-1.0f, 1.0f},
            field("contrast", "Contrast", &Zone::contrast) | attr::Speed{0.01f} | attr::Range{0.0f, 2.0f},
            field("saturation", "Saturation", &Zone::saturation) | attr::Speed{0.01f} | attr::Range{0.0f, 2.0f},
            field("vignette", "Vignette", &Zone::vignette) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f},
            field("color_table_strength", "Table strength", &Zone::color_table_strength) | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f});
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const ImageZone& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, ImageZone& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::ImageZone);
