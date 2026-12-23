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

    void DrawList::write_object(const RenderableSnapshot& renderable, const DrawItem& item) {
        for (const auto& row : rows_of(remember(renderable)))
            m_object_data.push_back(row);

        const auto& material = *item.material;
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

    void DrawList::build(const RenderScene& scene, const resources::ResourceManager& resources) {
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
            item.can_hide_others = item.has_bounds && !renderable.is_deformed() &&
                                   item.material->alpha_mode == resources::AlphaMode::Opaque &&
                                   item.material->transmission <= 0.0f &&
                                   (item.material->shader == resources.default_shader() ||
                                    item.material->shader == resources.terrain_shader());
            if (item.has_bounds) {
                item.bounds = placed(renderable.bounds, renderable.model_matrix);
                item.radius = item.bounds.half_extents().length();
            }
            if (std::ranges::any_of(renderable.parameters, is_custom))
                item.parameters = &renderable.parameters;
            write_object(renderable, item);
            m_entities.push_back(renderable.entity_id);
            m_deformed.push_back(renderable.is_deformed() ? &renderable : nullptr);
            m_items.push_back(item);
        }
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
