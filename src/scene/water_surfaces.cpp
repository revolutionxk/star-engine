#include "star/scene/water_surfaces.hpp"

#include <algorithm>
#include <ranges>
#include <string>

#include "star/physics/components/water.hpp"
#include "star/physics/water_waves.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::scene {
    constexpr u32 CELLS = 160;
    constexpr f32 NOT_RUNNING = -1.0f;

    static resources::Mesh even_grid() {
        constexpr u32 ROW = CELLS + 1;
        resources::Mesh mesh;
        mesh.vertices.reserve(ROW * ROW);
        for (u32 z = 0; z < ROW; ++z)
            for (u32 x = 0; x < ROW; ++x) {
                const Vector2 at{static_cast<f32>(x) / CELLS, static_cast<f32>(z) / CELLS};
                mesh.vertices.push_back({.position = {at.x * 2.0f - 1.0f, 0.0f, at.y * 2.0f - 1.0f},
                                         .normal = Vector3::up(),
                                         .tex_coords = at,
                                         .tangent = {1.0f, 0.0f, 0.0f, 1.0f}});
            }
        mesh.indices.reserve(CELLS * CELLS * 6);
        for (u32 z = 0; z < CELLS; ++z)
            for (u32 x = 0; x < CELLS; ++x) {
                const u32 near = z * ROW + x;
                const u32 far = near + ROW;
                mesh.indices.insert(mesh.indices.end(), {near, far + 1, far, near, near + 1, far + 1});
            }
        return mesh;
    }

    static void dress(const components::Water& water, resources::Material& material,
                      const resources::ResourceManager& resources) {
        const physics::WaterWaves waves{water};
        const auto wave = [&waves](const std::size_t index) {
            const auto& [turns, height, pace] = waves.all()[index];
            return Vector4{turns.x, turns.y, height, pace};
        };
        material.shader = resources.water_shader();
        material.alpha_mode = resources::AlphaMode::Blend;
        material.transmission = 1.0f;
        material.double_sided = true;
        material.inputs.values = {
            {"u_waterStyle", {water.choppiness, water.ripples, water.foam, waves.highest()}},
            {"u_waterMotion",
             {water.shown_clock > 0.0f ? water.shown_clock : NOT_RUNNING, water.flow.x, water.flow.y, 0.0f}},
            {"u_waterColor", {water.color.x, water.color.y, water.color.z, std::max(water.clarity, 0.01f)}},
            {"u_waterWave0", wave(0)},
            {"u_waterWave1", wave(1)},
            {"u_waterWave2", wave(2)},
            {"u_waterWave3", wave(3)},
        };
    }

    void WaterSurfaces::begin() noexcept {
        for (auto& surface : m_surfaces | std::views::values)
            surface.is_present = false;
    }

    void WaterSurfaces::add(const ecs::Entity& entity, const components::Water& water, const Vector3& place,
                            resources::ResourceManager& resources, std::vector<rendering::WaterSnapshot>& out) {
        if (water.size.x <= 0.0f || water.size.y <= 0.0f)
            return;
        if (!m_grid.is_valid())
            m_grid = resources.add("__water_grid", even_grid());
        auto& surface = m_surfaces[entity.id()];
        surface.is_present = true;
        if (!surface.material.is_valid())
            surface.material = resources.add("__water_" + std::to_string(entity.id()), resources::Material{});
        dress(water, *resources.get(surface.material), resources);
        out.push_back(
            {.entity_id = entity.id(), .center = place, .look = water, .mesh = m_grid, .material = surface.material});
    }

    void WaterSurfaces::end(resources::ResourceManager& resources) {
        std::erase_if(m_surfaces, [&resources](const auto& entry) {
            if (!entry.second.is_present)
                resources.remove(entry.second.material);
            return !entry.second.is_present;
        });
        if (m_surfaces.empty() && m_grid.is_valid()) {
            resources.remove(m_grid);
            m_grid = {};
        }
    }
} // namespace star::scene
