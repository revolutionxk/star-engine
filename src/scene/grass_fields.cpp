#include "star/scene/grass_fields.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <ranges>
#include <span>
#include <string>

#include "ground_growth.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::scene {
    constexpr f32 CELL = 8.0f;
    constexpr u32 MOST_BLADES = 16000;
    constexpr u32 STROKE_FRAMES = 6;
    constexpr f32 THINNING = 30.0f;
    constexpr f32 SPARE = 1.1f;
    constexpr u32 BLADE_VERTICES = 7;
    constexpr std::array<f32, 5> LEVELS_FROM{0.1f, 0.18f, 0.28f, 0.45f, 0.7f};
    constexpr f32 PLAIN_FROM = 0.28f;
    constexpr std::array<f32, 4> HEIGHTS{0.0f, 0.36f, 0.7f, 1.0f};
    constexpr std::array<u32, 15> WHOLE_BLADE{0, 1, 3, 0, 3, 2, 2, 3, 5, 2, 5, 4, 4, 5, 6};
    constexpr std::array<u32, 9> BENT_BLADE{0, 1, 3, 0, 3, 2, 2, 3, 6};
    constexpr std::array<u32, 3> PLAIN_BLADE{0, 1, 6};

    static u32 blades_of(const f32 thickness, const f32 cell) {
        return std::clamp(static_cast<u32>(std::lround(thickness * cell * cell)), 1u, MOST_BLADES);
    }

    static u32 kept_from(const f32 away, const u32 blades) {
        const f32 share = SPARE / (1.0f + THINNING * away * away);
        return std::min(static_cast<u32>(std::ceil(share * static_cast<f32>(blades))), blades);
    }

    static resources::Mesh blades_in(const f32 cell, const u32 blades) {
        resources::Mesh mesh;
        mesh.vertices.reserve(static_cast<std::size_t>(blades) * BLADE_VERTICES);
        std::mt19937 dice{blades};
        std::uniform_real_distribution<f32> any{0.0f, 1.0f};
        const f32 stir = cell / std::sqrt(static_cast<f32>(blades));
        for (u32 i = 0; i < blades; ++i) {
            const auto number = static_cast<f64>(i);
            const auto across = static_cast<f32>(std::fmod(0.5 + number * 0.7548776662466927, 1.0));
            const auto down = static_cast<f32>(std::fmod(0.5 + number * 0.5698402909980532, 1.0));
            const f32 x = (across - 0.5f) * cell + (any(dice) - 0.5f) * stir;
            const f32 z = (down - 0.5f) * cell + (any(dice) - 0.5f) * stir;
            const f32 turn = radians(any(dice) * 360.0f);
            const Vector3 facing{std::cos(turn), 0.0f, std::sin(turn)};
            const Vector4 chance{any(dice), any(dice), any(dice), any(dice)};
            const f32 rank = (static_cast<f32>(i) + 0.5f) / static_cast<f32>(blades);
            for (u32 corner = 0; corner < BLADE_VERTICES; ++corner)
                mesh.vertices.push_back(
                    {.position = {x, HEIGHTS[corner / 2], z},
                     .normal = facing,
                     .tex_coords = {corner == 6 ? 0.0f : static_cast<f32>(corner % 2) * 2.0f - 1.0f, rank},
                     .tangent = chance});
        }
        const auto draw = [](std::vector<u32>& indices, const std::span<const u32> shape, const u32 count) {
            const auto first = static_cast<u32>(indices.size());
            for (u32 i = 0; i < count; ++i)
                for (const u32 corner : shape)
                    indices.push_back(i * BLADE_VERTICES + corner);
            return resources::MeshLevel{.first = first, .count = static_cast<u32>(indices.size()) - first};
        };
        draw(mesh.indices, WHOLE_BLADE, blades);
        for (const f32 away : LEVELS_FROM) {
            auto level = draw(mesh.coarse.indices, away < PLAIN_FROM ? std::span<const u32>{BENT_BLADE} : PLAIN_BLADE,
                              kept_from(away, blades));
            level.first += static_cast<u32>(mesh.indices.size());
            level.error = away;
            mesh.coarse.levels.push_back(level);
        }
        return mesh;
    }

    static resources::Texture ground_of(const resources::Terrain& terrain, const components::Grass& grass,
                                        const components::Terrain& land) {
        const GroundGrowth growth{terrain, land, grass.grows_on, grass.steepest};
        resources::Texture ground{.width = terrain.side, .height = terrain.side, .use = resources::TextureUse::Table};
        ground.pixels.reserve(static_cast<std::size_t>(terrain.side) * terrain.side * 4);
        for (u32 z = 0; z < terrain.side; ++z)
            for (u32 x = 0; x < terrain.side; ++x) {
                const u16 height = terrain.heights[terrain.index(x, z)];
                ground.pixels.insert(ground.pixels.end(),
                                     {static_cast<u8>(height >> 8), static_cast<u8>(height & 0xFF),
                                      static_cast<u8>(std::lround(growth.at(x, z) * 255.0f)), u8{255}});
            }
        return ground;
    }

    static std::vector<rendering::GrassCell>
    cells_of(const resources::Terrain& terrain, const resources::Texture& ground, const f32 height, const u32 across) {
        std::vector<rendering::GrassCell> cells(static_cast<std::size_t>(across) * across);
        const u32 last = terrain.side - 1;
        for (u32 row = 0; row < across; ++row)
            for (u32 column = 0; column < across; ++column) {
                auto& cell = cells[static_cast<std::size_t>(row) * across + column];
                f32 low = 1.0f;
                f32 high = 0.0f;
                for (u32 z = row * last / across; z <= std::min((row + 1) * last / across + 1, last); ++z)
                    for (u32 x = column * last / across; x <= std::min((column + 1) * last / across + 1, last); ++x) {
                        const auto index = terrain.index(x, z);
                        low = std::min(low, terrain.height(x, z));
                        high = std::max(high, terrain.height(x, z));
                        cell.is_bare = cell.is_bare && ground.pixels[index * 4 + 2] == 0;
                    }
                cell.low = low * height;
                cell.high = high * height;
            }
        return cells;
    }

    void GrassFields::begin() noexcept {
        for (auto& field : m_fields | std::views::values)
            field.is_present = false;
    }

    void GrassFields::dress(const Field& field, const components::Grass& grass, const components::Terrain& terrain,
                            const Vector3& place, resources::ResourceManager& resources) {
        const auto* shape = resources.get(terrain.terrain);
        auto& material = *resources.get(field.material);
        const auto last = static_cast<f32>(shape->side - 1);
        const auto color = [](const Color3& value) { return Vector4{value.x, value.y, value.z, 1.0f}; };
        const auto layer = grass.grows_on == components::GroundLayer::Everywhere
                               ? std::size_t{0}
                               : static_cast<std::size_t>(grass.grows_on) - 1;
        Vector4 soil = color((grass.root + grass.tip) * 0.5f);
        if (const auto* under = resources.get(terrain.layers[layer])) {
            soil = under->albedo_color;
            if (const auto* image = resources.get(under->albedo_texture))
                soil = {soil.x * image->average.x, soil.y * image->average.y, soil.z * image->average.z, 1.0f};
        }
        material.shader = resources.grass_shader();
        material.normal_texture = field.ground;
        material.double_sided = true;
        material.inputs.values = {
            {"u_grassPlace",
             {place.x - terrain.size * 0.5f, place.z - terrain.size * 0.5f, last / terrain.size, terrain.height}},
            {"u_grassBlade", {grass.height, grass.height_change, grass.width, grass.lean}},
            {"u_grassWind", {grass.wind.x, grass.wind.y, grass.dryness, last}},
            {"u_grassRoot", color(grass.root)},
            {"u_grassTip", color(grass.tip)},
            {"u_grassDry", color(grass.dry)},
            {"u_grassGround", soil},
        };
    }

    void GrassFields::add(const ecs::Entity& entity, const components::Grass& grass, const components::Terrain& terrain,
                          const Vector3& place, resources::ResourceManager& resources,
                          std::vector<rendering::GrassSnapshot>& out) {
        const auto* land = resources.get(terrain.terrain);
        if (!land || land->side < 2 || terrain.size <= 0.0f)
            return;
        auto& field = m_fields[entity.id()];
        field.is_present = true;
        ++field.age;
        const std::string name = "__grass_" + std::to_string(entity.id());
        const auto across = std::max(static_cast<u32>(std::ceil(terrain.size / CELL)), 1u);
        const f32 cell = terrain.size / static_cast<f32>(across);

        const Shape shape{.terrain = terrain.terrain,
                          .revision = land->revision,
                          .size = terrain.size,
                          .height = terrain.height,
                          .cliffs_from = terrain.cliffs_from,
                          .steepest = grass.steepest,
                          .grows_on = grass.grows_on};
        if (!field.cells || (field.shape != shape && field.age >= STROKE_FRAMES)) {
            if (field.ground.is_valid())
                resources.remove(field.ground);
            auto ground = ground_of(*land, grass, terrain);
            field.cells = std::make_shared<const std::vector<rendering::GrassCell>>(
                cells_of(*land, ground, terrain.height, across));
            field.ground = resources.add(name + "_ground", std::move(ground));
            field.shape = shape;
            field.age = 0;
        }
        const u32 blades = blades_of(grass.thickness, cell);
        if (!field.mesh.is_valid() || field.blades != blades || field.cell != cell) {
            if (field.mesh.is_valid())
                resources.remove(field.mesh);
            field.mesh = resources.add(name, blades_in(cell, blades));
            field.blades = blades;
            field.cell = cell;
        }
        if (!field.material.is_valid())
            field.material = resources.add(name, resources::Material{});
        dress(field, grass, terrain, place, resources);

        if (field.cells->size() != static_cast<std::size_t>(across) * across)
            return;
        out.push_back({.entity_id = entity.id(),
                       .corner = place - Vector3{terrain.size * 0.5f, 0.0f, terrain.size * 0.5f},
                       .cell = cell,
                       .across = across,
                       .cells = field.cells,
                       .mesh = field.mesh,
                       .material = field.material,
                       .blade = grass.height,
                       .reach = grass.reach,
                       .cast_shadow = grass.cast_shadow});
    }

    void GrassFields::forget(const Field& field, resources::ResourceManager& resources) {
        if (field.mesh.is_valid())
            resources.remove(field.mesh);
        if (field.ground.is_valid())
            resources.remove(field.ground);
        if (field.material.is_valid())
            resources.remove(field.material);
    }

    void GrassFields::end(resources::ResourceManager& resources) {
        std::erase_if(m_fields, [&resources](const auto& entry) {
            if (!entry.second.is_present)
                forget(entry.second, resources);
            return !entry.second.is_present;
        });
    }
} // namespace star::scene
