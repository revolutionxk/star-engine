#pragma once

#include <array>

#include "star/core/handle.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"
#include "star/physics/collision_layers.hpp"
#include "star/resources/terrain/terrain.hpp"

namespace star::resources {
    struct Material;
} // namespace star::resources

namespace star::components {
    enum class GroundLayer : u8 {
        Everywhere,
        First,
        Second,
        Third,
        Fourth
    };

    inline constexpr reflection::attr::EnumOptions GROUND_LAYERS{"Everywhere", "First material", "Second material",
                                                                 "Third material", "Fourth material"};

    struct Terrain {
        Handle<resources::Terrain> terrain{};
        std::array<Handle<resources::Material>, resources::Terrain::LAYERS> layers{};
        f32 size{256.0f};
        f32 height{60.0f};
        f32 ground_size{4.0f};
        f32 cliffs_size{9.0f};
        f32 third_size{4.0f};
        f32 fourth_size{4.0f};
        f32 cliffs_from{38.0f};
        f32 relief{0.5f};
        bool cast_shadow{true};
        bool collides{true};
        f32 friction{0.8f};
        u8 layer{physics::DEFAULT_LAYER};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Terrain> {
        using Terrain = components::Terrain;
        static constexpr std::string_view name = "Terrain";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("size", "Size", &Terrain::size) | attr::Speed{1.0f} | attr::Range{1.0f, 100000.0f} |
                attr::Tooltip{"Meters from one side to the other, with the entity in the middle. It never turns"},
            field("height", "Height", &Terrain::height) | attr::Speed{0.25f} | attr::Range{0.1f, 10000.0f} |
                attr::Tooltip{"Meters from the lowest to the highest it can reach"},
            field("cliffs_from", "Cliffs from", &Terrain::cliffs_from) | attr::Speed{0.25f} | attr::Range{0.0f, 90.0f} |
                attr::Tooltip{"Degrees where the ground turns into the second material by itself. 90 never does"},
            field("relief", "Relief", &Terrain::relief) | attr::Speed{0.01f} | attr::Range{0.0f, 4.0f} |
                attr::Tooltip{"How much the light and dark of the textures stand out as bumps"},
            field("cast_shadow", "Cast shadow", &Terrain::cast_shadow),
            field("ground_size", "Ground", &Terrain::ground_size) | attr::Group{"Meters of each texture"} |
                attr::Speed{0.05f} | attr::Range{0.05f, 10000.0f},
            field("cliffs_size", "Cliffs", &Terrain::cliffs_size) | attr::Speed{0.05f} | attr::Range{0.05f, 10000.0f},
            field("third_size", "Third", &Terrain::third_size) | attr::Speed{0.05f} | attr::Range{0.05f, 10000.0f},
            field("fourth_size", "Fourth", &Terrain::fourth_size) | attr::Speed{0.05f} | attr::Range{0.05f, 10000.0f},
            field("collides", "Collides", &Terrain::collides) | attr::Group{"Physics"},
            field("friction", "Friction", &Terrain::friction) | attr::EnabledBy{"collides"} | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f},
            field("layer", "Layer", &Terrain::layer) | attr::CollisionLayer{});
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const Terrain& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, Terrain& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::Terrain);
