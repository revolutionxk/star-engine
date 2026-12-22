#include "star/rendering/indirect/trace_scene.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "star/resources/mesh/mesh_bvh.hpp"

namespace star::rendering {
    struct LightSample {
        Vector3 way;
        Vector3 light;
        f32 distance{0.0f};
    };

    static f32 strength_of(const Vector3& color) {
        return color.x * 0.2126f + color.y * 0.7152f + color.z * 0.0722f;
    }

    static std::optional<LightSample> sample(const TraceLight& light, const Vector3& place, const Vector3& normal) {
        if (light.is_directional) {
            const f32 facing = -normal.dot(light.direction);
            if (facing <= 0.0f)
                return std::nullopt;
            return LightSample{-light.direction, light.color * facing, std::numeric_limits<f32>::max()};
        }

        const Vector3 to_light = light.position - place;
        const f32 squared = std::max(to_light.length_squared(), 1e-3f);
        if (squared >= light.range * light.range)
            return std::nullopt;
        const f32 distance = std::sqrt(squared);
        const Vector3 way = to_light / distance;
        const f32 facing = normal.dot(way);
        if (facing <= 0.0f)
            return std::nullopt;

        const f32 ratio = squared / (light.range * light.range);
        const f32 window = std::clamp(1.0f - ratio * ratio, 0.0f, 1.0f);
        const f32 cone = std::clamp(-way.dot(light.direction) * light.cone_scale + light.cone_offset, 0.0f, 1.0f);
        const f32 reaching = window * window / squared * cone * cone * facing;
        return reaching > 0.0f ? std::optional{LightSample{way, light.color * reaching, distance}} : std::nullopt;
    }

    TraceScene::TraceScene(std::vector<TraceObject> objects, std::vector<TraceLight> lights)
        : m_objects(std::move(objects)), m_lights(std::move(lights)) {
        std::vector<AABB> boxes;
        std::vector<Piece> pieces;
        for (u32 i = 0; i < m_objects.size(); ++i)
            for (const auto& [root, box] : m_objects[i].mesh->parts()) {
                boxes.push_back(box.transformed(m_objects[i].to_world));
                pieces.push_back({i, root});
            }
        m_tree = math::Bvh{boxes};
        m_pieces.reserve(pieces.size());
        for (const u32 index : m_tree.order())
            m_pieces.push_back(pieces[index]);
    }

    bool TraceScene::closest(const Vector3& origin, const Vector3& direction, f32 reach, TraceHit& hit) const {
        resources::MeshHit found;
        const TraceObject* object = nullptr;
        m_tree.walk(origin, direction, reach, [&](const u32 slot, f32& limit) {
            const auto [index, part] = m_pieces[slot];
            const auto& candidate = m_objects[index];
            if (candidate.mesh->closest(candidate.to_local.transform_point(origin),
                                        candidate.to_local.transform_direction(direction), limit, found, part))
                object = &candidate;
            return false;
        });
        if (!object)
            return false;

        const auto& inverse = object->to_local;
        const Vector3 n = found.normal;
        const Vector3 normal = Vector3{inverse(0, 0) * n.x + inverse(0, 1) * n.y + inverse(0, 2) * n.z,
                                       inverse(1, 0) * n.x + inverse(1, 1) * n.y + inverse(1, 2) * n.z,
                                       inverse(2, 0) * n.x + inverse(2, 1) * n.y + inverse(2, 2) * n.z}
                                   .normalized();
        const bool is_behind = normal.dot(direction) > 0.0f;
        hit = {found.distance, is_behind ? -normal : normal, is_behind && !object->is_two_sided, object};
        return true;
    }

    bool TraceScene::blocks(const Vector3& origin, const Vector3& direction, f32 reach) const {
        bool is_blocked = false;
        m_tree.walk(origin, direction, reach, [&](const u32 slot, const f32& limit) {
            const auto [index, part] = m_pieces[slot];
            const auto& object = m_objects[index];
            is_blocked = object.mesh->blocks(object.to_local.transform_point(origin),
                                             object.to_local.transform_direction(direction), limit, part);
            return is_blocked;
        });
        return is_blocked;
    }

    Vector3 TraceScene::direct_light(const Vector3& place, const Vector3& normal, const f32 random) const {
        Vector3 sum{0.0f, 0.0f, 0.0f};
        f32 total = 0.0f;
        for (const auto& light : m_lights) {
            const auto taken = sample(light, place, normal);
            if (!taken)
                continue;
            if (!light.is_directional)
                total += strength_of(taken->light);
            else if (!blocks(place, taken->way, taken->distance))
                sum += taken->light;
        }
        if (total <= 0.0f)
            return sum;

        f32 wanted = random * total;
        for (const auto& light : m_lights) {
            const auto taken = light.is_directional ? std::nullopt : sample(light, place, normal);
            if (!taken)
                continue;
            const f32 strength = strength_of(taken->light);
            wanted -= strength;
            if (wanted > 0.0f)
                continue;
            if (!blocks(place, taken->way, taken->distance * 0.999f))
                sum += taken->light * (total / strength);
            break;
        }
        return sum;
    }
} // namespace star::rendering
