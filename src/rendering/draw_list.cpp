#include "star/rendering/draw_list.hpp"

#include <algorithm>
#include <tuple>

#include "star/core/job_system.hpp"
#include "star/rendering/frustum.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr f32 PUSHER_EDGE = 1.8f;
    constexpr f32 SHRINKING_SHARE = 0.08f;

    static AABB placed(const AABB& local, const Matrix4& model) {
        const Vector3 center = model.transform_point(local.center());
        const Vector3 half = local.half_extents();
        const auto reach = [&](const u32 row) {
            return std::abs(model(0, row)) * half.x + std::abs(model(1, row)) * half.y +
                   std::abs(model(2, row)) * half.z;
        };
        const Vector3 extents{reach(0), reach(1), reach(2)};
        return {center - extents, center + extents};
    }

    static std::array<Vector4, 3> rows_of(const Matrix4& matrix) {
        const auto row = [&matrix](const u32 i) {
            return Vector4{matrix(0, i), matrix(1, i), matrix(2, i), matrix(3, i)};
        };
        return {row(0), row(1), row(2)};
    }

    static bool is_mirrored(const Matrix4& model) {
        const Vector3 x{model(0, 0), model(0, 1), model(0, 2)};
        const Vector3 y{model(1, 0), model(1, 1), model(1, 2)};
        const Vector3 z{model(2, 0), model(2, 1), model(2, 2)};
        return x.dot(y.cross(z)) < 0.0f;
    }

    static f32 largest_scale(const Matrix4& model) {
        const auto length = [&model](const u32 axis) {
            return Vector3{model(axis, 0), model(axis, 1), model(axis, 2)}.length();
        };
        return std::max({length(0), length(1), length(2), 1e-6f});
    }

    static bool is_custom(const MaterialProperty& property) {
        return property.name != uniforms::BASE_COLOR && property.name != uniforms::MATERIAL_PARAMS &&
               property.name != uniforms::EMISSIVE_COLOR;
    }

    DrawList::DrawList(graphics::Device& device)
        : m_objects(device, graphics::TextureFormat::RGBA32F, sizeof(Vector4), "Objects") {}

    const Matrix4& DrawList::remember(const RenderableSnapshot& renderable) {
        m_places[renderable.entity_id] = renderable.model_matrix;
        const auto before = m_places_before.find(renderable.entity_id);
        return before != m_places_before.end() ? before->second : renderable.model_matrix;
    }

    void DrawList::write_finish(const RenderableSnapshot& renderable, const resources::Material& material) {
        Vector4 base = material.albedo_color;
        Vector2 metal_rough{material.metallic, material.roughness};
        Vector3 emissive{material.emissive_color.x, material.emissive_color.y, material.emissive_color.z};
        for (const auto& property : renderable.parameters) {
            const auto* value = std::get_if<Vector4>(&property.value);
            if (value == nullptr)
                continue;
            if (property.name == uniforms::BASE_COLOR)
                base = *value;
            else if (property.name == uniforms::MATERIAL_PARAMS)
                metal_rough = {value->x, value->y};
            else if (property.name == uniforms::EMISSIVE_COLOR)
                emissive = {value->x, value->y, value->z};
        }
        emissive = emissive * material.emissive_strength;

        const f32 normal_scale = material.normal_texture.is_valid() ? material.normal_scale : 0.0f;
        const f32 occlusion = material.occlusion_texture.is_valid() ? material.occlusion_strength : 0.0f;
        m_object_data.push_back(base);
        m_object_data.emplace_back(metal_rough.x, metal_rough.y, normal_scale, occlusion);
        m_object_data.emplace_back(emissive.x, emissive.y, emissive.z, material.alpha_cutoff);
        m_object_data.emplace_back(material.clearcoat, material.clearcoat_roughness,
                                   (renderable.receive_shadow ? 1.0f : 0.0f) +
                                       (renderable.receives_decals ? 2.0f : 0.0f),
                                   material.double_sided ? 1.0f : 0.0f);
        const auto scaled = [](const Vector4& color, const f32 amount, const f32 last) {
            return Vector4{color.x * amount, color.y * amount, color.z * amount, last};
        };
        m_object_data.push_back(scaled(material.sheen_color, material.sheen, material.transmission));
        m_object_data.push_back(scaled(material.subsurface_color, material.subsurface, material.refraction));
    }

    f32 DrawList::write_rows(const std::vector<Vector4>& rows) {
        if (rows.empty())
            return 0.0f;
        const auto first = static_cast<f32>(m_object_data.size());
        m_object_data.insert(m_object_data.end(), rows.begin(), rows.end());
        return first;
    }

    void DrawList::write_deformations(const RenderScene& scene) {
        for (auto& item : m_items) {
            const auto* renderable = m_deformed[item.object];
            if (!renderable)
                continue;
            auto& now = m_deformations[renderable->entity_id];
            for (u32 i = 0; i < renderable->joint_count; ++i)
                for (const auto& row : rows_of(scene.joints[renderable->first_joint + i]))
                    now.joints.push_back(row);
            const auto first = scene.offsets.begin() + renderable->first_offset;
            now.offsets.assign(first, first + renderable->offset_count);

            const auto known = m_deformations_before.find(renderable->entity_id);
            const auto* before = known != m_deformations_before.end() ? &known->second : &now;
            const f32 joints = write_rows(now.joints);
            const f32 offsets = write_rows(now.offsets);
            const f32 joints_before =
                before != &now && before->joints.size() == now.joints.size() ? write_rows(before->joints) : joints;
            const f32 offsets_before = before != &now ? write_rows(before->offsets) : offsets;
            item.deformation = write_rows({{joints, offsets, 0.0f, 0.0f}});
            item.deformation_before = write_rows({{joints_before, offsets_before, 0.0f, 0.0f}});
        }
    }

    static bool covers_everything(const resources::Material& material, const resources::ResourceManager& resources) {
        return material.alpha_mode == resources::AlphaMode::Opaque && material.transmission <= 0.0f &&
               (material.shader == resources.default_shader() || material.shader == resources.terrain_shader());
    }

    static Matrix4 turned_cell(const Vector3& center, const u32 quarter) {
        constexpr std::array<Vector2, 4> TURNS{{{1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, -1.0f}}};
        const auto [cosine, sine] = std::pair{TURNS[quarter % 4].x, TURNS[quarter % 4].y};
        Matrix4 place = Matrix4::translate(center);
        place(0, 0) = cosine;
        place(2, 0) = sine;
        place(0, 2) = -sine;
        place(2, 2) = cosine;
        return place;
    }

    void DrawList::add_grass(const GrassSnapshot& grass, const resources::ResourceManager& resources,
                             const Vector3& eye, const GroundDetail& detail) {
        const auto* mesh = resources.get(grass.mesh);
        const auto* material = resources.get(grass.material);
        const f32 reach = grass.reach * detail.reach;
        if (!mesh || !mesh->vertex_buffer.is_valid() || !material || !grass.cells || reach <= 0.0f)
            return;
        const Vector3 seen = (eye - grass.corner) / grass.cell;
        const f32 around = reach / grass.cell;
        const auto within = [&](const f32 cell) {
            return static_cast<u32>(std::clamp(cell, 0.0f, static_cast<f32>(grass.across)));
        };
        for (u32 row = within(seen.z - around); row < within(seen.z + around + 1.0f); ++row)
            for (u32 column = within(seen.x - around); column < within(seen.x + around + 1.0f); ++column) {
                const auto& cell = (*grass.cells)[static_cast<std::size_t>(row) * grass.across + column];
                if (cell.is_bare)
                    continue;
                const Vector3 low = grass.corner + Vector3{static_cast<f32>(column) * grass.cell, cell.low,
                                                           static_cast<f32>(row) * grass.cell};
                const Vector3 high = low + Vector3{grass.cell, cell.high - cell.low, grass.cell};
                const f32 away = eye.distance_to({std::clamp(eye.x, low.x, high.x), std::clamp(eye.y, low.y, high.y),
                                                  std::clamp(eye.z, low.z, high.z)}) /
                                 reach;
                if (away >= 1.0f)
                    continue;
                const Vector3 center{(low.x + high.x) * 0.5f, grass.corner.y, (low.z + high.z) * 0.5f};
                const Vector3 edge{grass.blade, grass.blade, grass.blade};
                DrawItem item{
                    .mesh = mesh,
                    .mesh_handle = grass.mesh,
                    .material = material,
                    .bounds = {low - edge, high + edge},
                    .has_bounds = true,
                    .casts_shadow = grass.cast_shadow,
                    .is_grass = true,
                    .away = away,
                    .rows = rows_of(turned_cell(center, column * 7 + row * 13 + (column * row) % 5)),
                    .object = static_cast<u32>(m_entities.size()),
                };
                item.radius = item.bounds.half_extents().length();
                m_object_data.insert(m_object_data.end(), item.rows.begin(), item.rows.end());
                m_object_data.emplace_back(1.0f, 1.0f, 1.0f, 1.0f);
                m_object_data.emplace_back(detail.share, 0.0f, 0.0f, 0.0f);
                m_object_data.emplace_back(eye.x, eye.y, eye.z, reach);
                m_object_data.emplace_back(0.0f, 0.0f, 1.0f, 0.0f);
                m_object_data.emplace_back(0.0f, 0.0f, 0.0f, 0.0f);
                m_object_data.emplace_back(0.0f, 0.0f, 0.0f, 0.0f);
                m_entities.push_back(grass.entity_id);
                m_deformed.push_back(nullptr);
                m_items.push_back(item);
            }
    }

    void DrawList::add_scattered(const ScatterSnapshot& scattered, const resources::ResourceManager& resources,
                                 const Vector3& eye, const GroundDetail& detail) {
        const auto* mesh = resources.get(scattered.mesh);
        const auto* chosen = resources.get(scattered.material);
        const auto* material = chosen ? chosen : resources.get(resources.default_material());
        const f32 reach = scattered.reach * detail.reach;
        if (!mesh || !mesh->vertex_buffer.is_valid() || !scattered.places || reach <= 0.0f)
            return;

        const auto end_of_objects = m_object_data.size();
        write_finish({.receive_shadow = scattered.receive_shadow}, *material);
        const std::vector<Vector4> finish{m_object_data.begin() + static_cast<std::ptrdiff_t>(end_of_objects),
                                          m_object_data.end()};
        m_object_data.resize(end_of_objects);

        const bool can_hide_others = covers_everything(*material, resources);
        for (const auto& place : *scattered.places) {
            const Vector3 spot = scattered.origin + Vector3{place(3, 0), place(3, 1), place(3, 2)};
            const f32 away = spot.distance_to(eye) / reach;
            if (away >= 1.0f)
                continue;
            const f32 grown = std::min((1.0f - away) / SHRINKING_SHARE, 1.0f);
            const auto model =
                Matrix4::translate(scattered.origin) * place * Matrix4::scale({grown, grown, grown}) * scattered.part;
            DrawItem item{
                .mesh = mesh,
                .mesh_handle = scattered.mesh,
                .material = material,
                .bounds = placed(mesh->bounds, model),
                .has_bounds = true,
                .casts_shadow = scattered.cast_shadow,
                .is_mirrored = is_mirrored(model),
                .can_hide_others = can_hide_others,
                .scale = largest_scale(model),
                .rows = rows_of(model),
                .object = static_cast<u32>(m_entities.size()),
            };
            item.radius = item.bounds.half_extents().length();
            m_object_data.insert(m_object_data.end(), item.rows.begin(), item.rows.end());
            m_object_data.insert(m_object_data.end(), finish.begin(), finish.end());
            m_entities.push_back(scattered.entity_id);
            m_deformed.push_back(nullptr);
            m_items.push_back(item);
        }
    }

    void DrawList::add_water(const WaterSnapshot& water, const resources::ResourceManager& resources) {
        const auto* mesh = resources.get(water.mesh);
        const auto* material = resources.get(water.material);
        if (!mesh || !mesh->vertex_buffer.is_valid() || !material)
            return;
        const Vector3 half{water.look.size.x * 0.5f, water.look.wave_height, water.look.size.y * 0.5f};
        DrawItem item{
            .mesh = mesh,
            .mesh_handle = water.mesh,
            .material = material,
            .bounds = {water.center - half, water.center + half},
            .has_bounds = true,
            .casts_shadow = false,
            .is_water = true,
            .rows = rows_of(Matrix4::translate(water.center) * Matrix4::scale({half.x, 1.0f, half.z})),
            .object = static_cast<u32>(m_entities.size()),
        };
        item.radius = item.bounds.half_extents().length();
        m_object_data.insert(m_object_data.end(), item.rows.begin(), item.rows.end());
        m_object_data.resize(m_object_data.size() + OBJECT_TEXELS - item.rows.size());
        m_entities.push_back(water.entity_id);
        m_deformed.push_back(nullptr);
        m_items.push_back(item);
    }

    void DrawList::press_grass(const RenderScene& scene) {
        for (const auto& item : m_items) {
            if (!item.is_grass)
                continue;
            const auto first = m_object_data.size();
            for (const auto& [foot, radius] : scene.grass_pushers) {
                const Vector3 edge = Vector3{radius, radius, radius} * PUSHER_EDGE;
                if (m_object_data.size() < first + MOST_PUSHERS && item.bounds.intersects({foot - edge, foot + edge}))
                    m_object_data.emplace_back(foot.x, foot.y, foot.z, radius);
            }
            auto& growth = m_object_data[static_cast<std::size_t>(item.object) * OBJECT_TEXELS + GRASS_TEXEL];
            growth.y = static_cast<f32>(first);
            growth.z = static_cast<f32>(m_object_data.size() - first);
        }
    }

    void DrawList::build(const RenderScene& scene, const resources::ResourceManager& resources, const Vector3& eye,
                         const GroundDetail& detail) {
        m_places_before.swap(m_places);
        m_places.clear();
        m_deformations_before.swap(m_deformations);
        m_deformations.clear();
        m_items.clear();
        m_entities.clear();
        m_deformed.clear();
        m_object_data.clear();

        const auto* plain = resources.get(resources.default_material());
        u32 object = 0;
        for (const auto& renderable : scene.renderables) {
            const auto* mesh = resources.get(renderable.mesh);
            if (!mesh || !mesh->vertex_buffer.is_valid() || !mesh->index_buffer.is_valid())
                continue;
            const auto* material = resources.get(renderable.material);

            DrawItem item{
                .mesh = mesh,
                .mesh_handle = renderable.mesh,
                .material = material ? material : plain,
                .has_bounds = renderable.has_bounds && renderable.bounds.is_valid(),
                .casts_shadow = renderable.cast_shadow,
                .is_mirrored = is_mirrored(renderable.model_matrix),
                .layer = renderable.layer,
                .object = object++,
            };
            item.rows = rows_of(renderable.model_matrix);
            item.scale = largest_scale(renderable.model_matrix);
            item.can_hide_others =
                item.has_bounds && !renderable.is_deformed() && covers_everything(*item.material, resources);
            if (item.has_bounds) {
                item.bounds = placed(renderable.bounds, renderable.model_matrix);
                item.radius = item.bounds.half_extents().length();
            }
            if (std::ranges::any_of(renderable.parameters, is_custom))
                item.parameters = &renderable.parameters;
            const auto before = rows_of(remember(renderable));
            m_object_data.insert(m_object_data.end(), before.begin(), before.end());
            write_finish(renderable, *item.material);
            m_entities.push_back(renderable.entity_id);
            m_deformed.push_back(renderable.is_deformed() ? &renderable : nullptr);
            m_items.push_back(item);
        }
        for (const auto& field : scene.grass)
            add_grass(field, resources, eye, detail);
        for (const auto& scattered : scene.scattered)
            add_scattered(scattered, resources, eye, detail);
        for (const auto& water : scene.waters)
            add_water(water, resources);
        press_grass(scene);
        write_deformations(scene);

        std::ranges::sort(m_items, {}, [](const DrawItem& item) {
            return std::tuple{item.layer, item.mesh, item.material, item.is_mirrored, item.object};
        });
        m_objects.upload(m_object_data);
    }

    void DrawList::cull(const Frustum& frustum, JobSystem* jobs, std::vector<u32>& visible) const {
        visible.clear();
        const auto count = static_cast<u32>(m_items.size());
        m_seen.assign(count, 0);
        const auto look = [&](const u32 begin, const u32 end) {
            for (u32 i = begin; i < end; ++i)
                m_seen[i] = !m_items[i].has_bounds || frustum.intersects_aabb(m_items[i].bounds) ? 1 : 0;
        };
        if (jobs && count >= PARALLEL_CULL_THRESHOLD)
            jobs->parallel_for(count, CULL_GRAIN, look);
        else if (count > 0)
            look(0, count);
        for (u32 i = 0; i < count; ++i)
            if (m_seen[i] != 0)
                visible.push_back(i);
    }
} // namespace star::rendering
