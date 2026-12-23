#pragma once

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/physics/collision_layers.hpp"
#include "star/resources/source/asset_id.hpp"
#include "star/scene/components/terrain.hpp"

namespace star::components {
    struct Scatter {
        resources::PrefabRef object;
        bool enabled{true};
        GroundLayer grows_on{GroundLayer::First};
        f32 amount{4.0f};
        f32 spacing{2.0f};
        f32 steepest{30.0f};
        Vector2 heights{0.0f, 10000.0f};
        Vector2 sizes{0.8f, 1.3f};
        f32 follows_slope{0.3f};
        f32 sinks{0.05f};
        bool turns{true};
        u32 seed{1};
        f32 reach{220.0f};
        bool collides{true};
        u8 layer{physics::DEFAULT_LAYER};

        [[nodiscard]] bool operator==(const Scatter&) const = default;
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Scatter> {
        using Scatter = components::Scatter;
        static constexpr std::string_view name = "Scatter";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("object", "Object", &Scatter::object) |
                attr::Tooltip{"The prefab that is spread over the terrain this entity is in"},
            field("amount", "Amount", &Scatter::amount) | attr::Speed{0.05f} | attr::Range{0.0f, 1000.0f} |
                attr::Tooltip{"How many in each 1000 square meters"},
            field("spacing", "Spacing", &Scatter::spacing) | attr::Speed{0.05f} | attr::Range{0.0f, 200.0f} |
                attr::Tooltip{"The fewest meters from one to the next"},
            field("seed", "Seed", &Scatter::seed) | attr::Tooltip{"Another number, another arrangement"},
            field("grows_on", "Material", &Scatter::grows_on) | attr::Group{"Where"} | components::GROUND_LAYERS |
                attr::Tooltip{"Painting the terrain with it brings them, and painting over it takes them away"},
            field("steepest", "Steepest", &Scatter::steepest) | attr::Speed{0.25f} | attr::Range{0.0f, 90.0f} |
                attr::Tooltip{"Degrees of slope"},
            field("heights", "Heights", &Scatter::heights) | attr::Speed{0.5f} |
                attr::Tooltip{"From the lowest to the highest, in meters above the terrain's origin"},
            field("sizes", "Sizes", &Scatter::sizes) | attr::Group{"Each one"} | attr::Speed{0.01f} |
                attr::Tooltip{"From the smallest to the largest, compared with the prefab"},
            field("turns", "Turns", &Scatter::turns) | attr::Tooltip{"Each one faces another way"},
            field("follows_slope", "Follows slope", &Scatter::follows_slope) | attr::Speed{0.005f} |
                attr::Range{0.0f, 1.0f} | attr::Tooltip{"0 stands straight up, 1 lies along the ground"},
            field("sinks", "Sinks", &Scatter::sinks) | attr::Speed{0.005f} |
                attr::Tooltip{"Meters into the ground, which hides the base on a slope"},
            field("reach", "Reach", &Scatter::reach) | attr::Speed{1.0f} | attr::Range{5.0f, 5000.0f} |
                attr::Tooltip{"Meters from the camera to the last one"},
            field("collides", "Collides", &Scatter::collides) | attr::Group{"Physics"} |
                attr::Tooltip{"Uses the colliders of the prefab. None of them moves"},
            field("layer", "Layer", &Scatter::layer) | attr::CollisionLayer{},
            field("enabled", "Enabled", &Scatter::enabled));
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Scatter);
