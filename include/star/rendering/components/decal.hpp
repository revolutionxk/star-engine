#pragma once

#include <algorithm>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Material;
} // namespace star::resources

namespace star::components {
    struct Decal {
        Handle<resources::Material> material{};
        bool enabled{true};
        Vector3 size{1.0f, 1.0f, 0.5f};
        f32 opacity{1.0f};
        f32 color{1.0f};
        f32 relief{1.0f};
        f32 finish{1.0f};
        f32 glow{0.0f};
        f32 steepest{70.0f};
        f32 seen_from{0.0f};
        i32 order{0};
        f32 lasts{0.0f};
        f32 fades{1.0f};
        f32 age{0.0f};

        [[nodiscard]] f32 visibility() const noexcept {
            return lasts > 0.0f ? opacity * std::clamp((lasts - age) / std::max(fades, 1e-3f), 0.0f, 1.0f) : opacity;
        }
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Decal> {
        using Decal = components::Decal;
        static constexpr std::string_view name = "Decal";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("enabled", "Enabled", &Decal::enabled),
            field("size", "Size", &Decal::size) | attr::Speed{0.01f} |
                attr::Tooltip{"Width, height and how deep it reaches, in meters. It is projected forwards"},
            field("order", "Order", &Decal::order) | attr::Speed{0.05f} |
                attr::Tooltip{"Higher ones cover the lower ones. In the same order the newest is on top"},

            field("opacity", "Opacity", &Decal::opacity) | attr::Group{"Look"} | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f},
            field("color", "Color", &Decal::color) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much of the color of the surface it covers. A puddle covers little"},
            field("relief", "Relief", &Decal::relief) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much the normal map of the material takes the place of the one below"},
            field("finish", "Finish", &Decal::finish) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much the roughness and the metal of the material take the place of those below"},
            field("glow", "Glow", &Decal::glow) | attr::Speed{0.05f} | attr::Range{0.0f, 60.0f} |
                attr::Tooltip{"Its color gives light of its own"},
            field("steepest", "Steepest angle", &Decal::steepest) | attr::Speed{0.25f} | attr::Range{1.0f, 89.0f} |
                attr::Tooltip{"Surfaces that turn away more than this, in degrees, stay clean"},
            field("seen_from", "Seen from", &Decal::seen_from) | attr::Speed{0.25f} | attr::Range{0.0f, 10000.0f} |
                attr::Tooltip{"Meters where it fades from view. 0 is any distance"},

            field("lasts", "Lasts", &Decal::lasts) | attr::Group{"Time"} | attr::Speed{0.05f} |
                attr::Range{0.0f, 36000.0f} | attr::Tooltip{"Seconds until the entity goes away in the game. 0 stays"},
            field("fades", "Fades in", &Decal::fades) | attr::Speed{0.02f} | attr::Range{0.0f, 600.0f} |
                attr::Tooltip{"The last seconds, when it disappears little by little"},
            field("age", "Age", &Decal::age) | attr::GameOnly{} | attr::Transient{});
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const Decal& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, Decal& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::Decal);
