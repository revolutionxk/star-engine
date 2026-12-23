#include "star/scene/terrain_meshes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <string>

#include "star/rendering/render_scene.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::scene {
    constexpr u32 PATCH = resources::Terrain::PATCH;
    constexpr u32 ROW = PATCH + 1;
    constexpr u32 LEVELS = 6;
    constexpr std::array<Vector4, resources::Terrain::LAYERS> BARE_LOOKS{
        Vector4{0.16f, 0.24f, 0.07f, 0.95f}, Vector4{0.27f, 0.25f, 0.23f, 0.9f}, Vector4{0.52f, 0.43f, 0.29f, 0.95f},
        Vector4{0.85f, 0.88f, 0.93f, 0.6f}};

    struct PatchIndices {
        std::vector<u32> indices;
        std::array<resources::MeshLevel, LEVELS> levels{};
    };

    static u32 border_sample(const u32 side, const u32 step) {
        switch (side) {
            case 0:
                return step;
            case 1:
                return step * ROW + PATCH;
            case 2:
                return PATCH * ROW + PATCH - step;
            default:
                return (PATCH - step) * ROW;
        }
    }

    static const PatchIndices& patch_indices() {
        static const PatchIndices all = [] {
            PatchIndices made;
            for (u32 level = 0; level < LEVELS; ++level) {
                const u32 step = 1u << level;
                const auto first = static_cast<u32>(made.indices.size());
                for (u32 z = 0; z < PATCH; z += step)
                    for (u32 x = 0; x < PATCH; x += step) {
                        const u32 near = z * ROW + x;
                        const u32 far = near + step * ROW;
                        made.indices.insert(made.indices.end(), {near, far + step, far, near, near + step, far + step});
                    }
                for (u32 side = 0; side < 4; ++side)
                    for (u32 at = 0; at < PATCH; at += step) {
                        const u32 from = border_sample(side, at);
                        const u32 to = border_sample(side, at + step);
                        const u32 below_from = ROW * ROW + side * ROW + at;
                        const u32 below_to = below_from + step;
                        made.indices.insert(made.indices.end(), {from, below_to, to, from, below_from, below_to});
                    }
                made.levels[level] = {.first = first, .count = static_cast<u32>(made.indices.size()) - first};
            }
            return made;
        }();
        return all;
    }

    static f32 error_of(const resources::Terrain& terrain, const u32 left, const u32 top, const u32 step) {
        f32 worst = 0.0f;
        for (u32 z = 0; z < PATCH; z += step)
            for (u32 x = 0; x < PATCH; x += step) {
                const f32 near_left = terrain.height(left + x, top + z);
                const f32 near_right = terrain.height(left + x + step, top + z);
                const f32 far_left = terrain.height(left + x, top + z + step);
                const f32 far_right = terrain.height(left + x + step, top + z + step);
                for (u32 dz = 0; dz <= step; ++dz)
                    for (u32 dx = 0; dx <= step; ++dx) {
                        const f32 across = static_cast<f32>(dx) / static_cast<f32>(step);
                        const f32 down = static_cast<f32>(dz) / static_cast<f32>(step);
                        const f32 drawn =
                            across > down
                                ? near_left + (near_right - near_left) * across + (far_right - near_right) * down
                                : near_left + (far_left - near_left) * down + (far_right - far_left) * across;
                        worst = std::max(worst, std::abs(drawn - terrain.height(left + x + dx, top + z + dz)));
                    }
            }
        return worst;
    }

    static resources::Mesh mesh_of(const resources::Terrain& terrain, const u32 column, const u32 row, const f32 size,
                                   const f32 height) {
        const u32 left = column * PATCH;
        const u32 top = row * PATCH;
        const u32 last = terrain.side - 1;
        const f32 step = size / static_cast<f32>(last);
        const auto vertex_at = [&](const u32 x, const u32 z) {
            const auto rise = [&](const u32 from_x, const u32 from_z, const u32 to_x, const u32 to_z) {
                return (terrain.height(from_x, from_z) - terrain.height(to_x, to_z)) * height /
                       static_cast<f32>(std::max(to_x - from_x, to_z - from_z));
            };
            const f32 across = rise(x > 0 ? x - 1 : 0, z, std::min(x + 1, last), z);
            const f32 down = rise(x, z > 0 ? z - 1 : 0, x, std::min(z + 1, last));
            const auto& paint = terrain.paint[terrain.index(x, z)];
            const Vector3 place{static_cast<f32>(x) * step - size * 0.5f, terrain.height(x, z) * height,
                                static_cast<f32>(z) * step - size * 0.5f};
            return graphics::Vertex{
                .position = place,
                .normal = Vector3{across, step, down}.normalized(),
                .tex_coords = {place.x, place.z},
                .tangent = {static_cast<f32>(paint[0]) / 255.0f, static_cast<f32>(paint[1]) / 255.0f,
                            static_cast<f32>(paint[2]) / 255.0f, static_cast<f32>(paint[3]) / 255.0f}};
        };

        resources::Mesh mesh;
        mesh.vertices.reserve(ROW * ROW + 4 * ROW);
        for (u32 z = 0; z < ROW; ++z)
            for (u32 x = 0; x < ROW; ++x)
                mesh.vertices.push_back(vertex_at(left + x, top + z));

        const auto& [indices, levels] = patch_indices();
        f32 worst = 0.0f;
        const auto full = levels[0].count;
        mesh.indices.assign(indices.begin(), indices.begin() + full);
        mesh.coarse.indices.assign(indices.begin() + full, indices.end());
        for (u32 level = 1; level < LEVELS; ++level) {
            worst = std::max(worst, error_of(terrain, left, top, 1u << level) * height);
            mesh.coarse.levels.push_back({.first = levels[level].first, .count = levels[level].count, .error = worst});
        }

        const f32 hem = worst + step;
        for (u32 side = 0; side < 4; ++side)
            for (u32 at = 0; at < ROW; ++at) {
                auto vertex = mesh.vertices[border_sample(side, at)];
                vertex.position.y -= hem;
                mesh.vertices.push_back(vertex);
            }
        mesh.bounds = mesh.bounding_box();
        return mesh;
    }

    void TerrainMeshes::begin() noexcept {
        for (auto& ground : m_grounds | std::views::values)
            ground.is_present = false;
    }

    static Vector4 where_it_grows(const components::GroundLayer ground) {
        using components::GroundLayer;
        const auto on = [ground](const GroundLayer layer) {
            return ground == GroundLayer::Everywhere || ground == layer ? 1.0f : 0.0f;
        };
        return {on(GroundLayer::First), on(GroundLayer::Second), on(GroundLayer::Third), on(GroundLayer::Fourth)};
    }

    static Vector4 shade_of(const components::Grass& grass) {
        const f32 leaves = grass.thickness * grass.height * grass.width;
        return {grass.reach, 1.0f - std::exp(-leaves), std::cos(radians(std::clamp(grass.steepest, 0.0f, 90.0f))),
                0.0f};
    }

    static Vector4 tint_of(const components::Grass& grass) {
        const Color3 middle = (grass.root + grass.tip) * 0.5f;
        return {middle.x, middle.y, middle.z, 0.0f};
    }

    void TerrainMeshes::dress(const components::Terrain& terrain, const components::Grass* grass,
                              resources::Material& material, const resources::ResourceManager& resources) {
        std::array<Handle<resources::Texture>, resources::Terrain::LAYERS> images;
        std::array<Vector4, resources::Terrain::LAYERS> looks = BARE_LOOKS;
        for (std::size_t i = 0; i < looks.size(); ++i)
            if (const auto* layer = resources.get(terrain.layers[i])) {
                images[i] = layer->albedo_texture;
                looks[i] = {layer->albedo_color.x, layer->albedo_color.y, layer->albedo_color.z, layer->roughness};
            }
        material.shader = resources.terrain_shader();
        material.albedo_texture = images[0];
        material.normal_texture = images[1];
        material.metallic_roughness_texture = images[2];
        material.emissive_texture = images[3];
        const auto per_meter = [](const f32 meters) { return 1.0f / std::max(meters, 0.01f); };
        const f32 steep = std::cos(radians(std::clamp(terrain.cliffs_from, 0.0f, 90.0f)));
        material.inputs.values = {
            {"u_groundLook0", looks[0]},
            {"u_groundLook1", looks[1]},
            {"u_groundLook2", looks[2]},
            {"u_groundLook3", looks[3]},
            {"u_groundRepeats",
             {per_meter(terrain.ground_size), per_meter(terrain.cliffs_size), per_meter(terrain.third_size),
              per_meter(terrain.fourth_size)}},
            {"u_groundStyle", {steep, terrain.relief, 0.0f, 0.0f}},
            {"u_groundGrass", grass ? where_it_grows(grass->grows_on) : Vector4{0.0f, 0.0f, 0.0f, 0.0f}},
            {"u_groundShade", grass ? shade_of(*grass) : Vector4{0.0f, 0.0f, 0.0f, 0.0f}},
            {"u_groundTint", grass ? tint_of(*grass) : Vector4{0.0f, 0.0f, 0.0f, 0.0f}},
        };
    }

    void TerrainMeshes::add(const ecs::Entity& entity, const components::Terrain& terrain,
                            const components::Grass* grass, const Vector3& place, resources::ResourceManager& resources,
                            std::vector<rendering::RenderableSnapshot>& out) {
        const auto* shape = resources.get(terrain.terrain);
        if (!shape || shape->side == 0)
            return;
        auto& ground = m_grounds[entity.id()];
        ground.is_present = true;
        const std::string name = "__terrain_" + std::to_string(entity.id());
        const u32 count = shape->patches();
        if (ground.terrain != terrain.terrain || ground.size != terrain.size || ground.height != terrain.height ||
            ground.patches.size() != static_cast<std::size_t>(count) * count) {
            forget(ground, resources);
            ground.terrain = terrain.terrain;
            ground.size = terrain.size;
            ground.height = terrain.height;
            ground.patches.resize(static_cast<std::size_t>(count) * count);
            ground.material = resources.add(name, resources::Material{});
        }
        dress(terrain, grass, *resources.get(ground.material), resources);

        for (u32 row = 0; row < count; ++row)
            for (u32 column = 0; column < count; ++column) {
                const auto index = static_cast<std::size_t>(row) * count + column;
                auto& patch = ground.patches[index];
                if (!patch.mesh.is_valid() || patch.revision != shape->patch_revisions[index]) {
                    if (patch.mesh.is_valid())
                        resources.remove(patch.mesh);
                    patch.mesh = resources.add(name + "_" + std::to_string(index),
                                               mesh_of(*shape, column, row, terrain.size, terrain.height));
                    patch.revision = shape->patch_revisions[index];
                }
                const auto* mesh = resources.get(patch.mesh);
                if (!mesh)
                    continue;
                out.push_back({.model_matrix = Matrix4::translate(place),
                               .world_position = place,
                               .mesh = patch.mesh,
                               .material = ground.material,
                               .entity_id = entity.id(),
                               .cast_shadow = terrain.cast_shadow,
                               .has_bounds = true,
                               .bounds = mesh->bounds});
            }
    }

    void TerrainMeshes::forget(Ground& ground, resources::ResourceManager& resources) {
        for (const auto& patch : ground.patches)
            if (patch.mesh.is_valid())
                resources.remove(patch.mesh);
        if (ground.material.is_valid())
            resources.remove(ground.material);
        ground.patches.clear();
        ground.material = {};
    }

    void TerrainMeshes::end(resources::ResourceManager& resources) {
        std::erase_if(m_grounds, [&resources](auto& entry) {
            if (!entry.second.is_present)
                forget(entry.second, resources);
            return !entry.second.is_present;
        });
    }
} // namespace star::scene
