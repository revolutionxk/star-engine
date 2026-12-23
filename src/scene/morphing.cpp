#include "star/scene/morphing.hpp"

#include <algorithm>
#include <cmath>

#include "star/animation/components/morphs.hpp"
#include "star/animation/pose.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::scene {
    constexpr f32 NOTHING = 1e-4f;

    static const f32* asked_weight(ecs::Entity entity, const std::string& name) {
        for (; entity.is_valid(); entity = entity.parent())
            if (const auto* morphs = entity.get<components::Morphs>())
                if (const auto it = morphs->weights.find(name); it != morphs->weights.end())
                    return &it->second;
        return nullptr;
    }

    std::vector<f32> morph_weights(const ecs::Entity& entity, const resources::Mesh& mesh,
                                   const resources::ResourceManager& resources) {
        std::vector<f32> weights;
        if (mesh.morphs.empty())
            return weights;
        const auto* pose = animation::pose_above(entity).pose;
        const auto* rig = pose ? resources.get(pose->rig) : nullptr;
        for (const auto& morph : mesh.morphs) {
            const auto* asked = asked_weight(entity, morph.name);
            const auto animated = rig && !asked ? rig->morph(morph.name) : std::nullopt;
            weights.push_back(asked                                         ? *asked
                              : animated && *animated < pose->morphs.size() ? pose->morphs[*animated]
                                                                            : morph.weight);
        }
        return weights;
    }

    std::vector<Vector4> morph_offsets(const resources::Mesh& mesh, const std::vector<f32>& weights) {
        if (std::ranges::all_of(weights, [](const f32 weight) { return std::abs(weight) < NOTHING; }))
            return {};
        std::vector<Vector4> offsets(mesh.vertices.size() * 2, Vector4{0.0f, 0.0f, 0.0f, 0.0f});
        for (std::size_t i = 0; i < weights.size(); ++i) {
            const f32 weight = weights[i];
            if (std::abs(weight) < NOTHING)
                continue;
            for (const auto& [vertex, position, normal] : mesh.morphs[i].moved) {
                auto& place = offsets[vertex * 2ul];
                place.x += position.x * weight;
                place.y += position.y * weight;
                place.z += position.z * weight;
                auto& facing = offsets[vertex * 2ul + 1];
                facing.x += normal.x * weight;
                facing.y += normal.y * weight;
                facing.z += normal.z * weight;
            }
        }
        return offsets;
    }

    static void collect_names(const ecs::Entity& entity, const resources::ResourceManager& resources,
                              std::vector<std::string>& names) {
        const auto* renderer = entity.get<components::MeshRenderer>();
        if (const auto* mesh = renderer ? resources.get(renderer->mesh) : nullptr)
            for (const auto& morph : mesh->morphs)
                if (!std::ranges::contains(names, morph.name))
                    names.push_back(morph.name);
        for (const auto& child : entity.children())
            collect_names(child, resources, names);
    }

    std::vector<std::string> morph_names(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        std::vector<std::string> names;
        if (entity.is_valid())
            collect_names(entity, resources, names);
        return names;
    }
} // namespace star::scene
