#include "star/scene/skinning.hpp"

#include <limits>

#include "star/animation/pose.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::scene {
    constexpr u32 NOWHERE = std::numeric_limits<u32>::max();

    std::vector<Vector3> SkinnedMesh::positions(const resources::Mesh& mesh) const {
        std::vector<Vector3> positions;
        positions.reserve(mesh.vertices.size());
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            const auto& [vertex_joints, weights] = mesh.skin.vertices[i];
            Vector3 position{0.0f, 0.0f, 0.0f};
            for (std::size_t k = 0; k < weights.size(); ++k)
                if (weights[k] > 0)
                    position +=
                        joints[static_cast<std::size_t>(vertex_joints[k])].transform_point(mesh.vertices[i].position) *
                        (static_cast<f32>(weights[k]) / 255.0f);
            positions.push_back(position);
        }
        return positions;
    }

    const std::vector<u32>& Skinning::places_of(const Handle<resources::Mesh> mesh, const Handle<resources::Rig> rig,
                                                const resources::ResourceManager& resources) {
        const auto [known, is_new] = m_places[mesh].try_emplace(rig);
        if (is_new)
            for (const auto& joint : resources.get(mesh)->skin.joints)
                known->second.push_back(resources.get(rig)->joint(joint).value_or(NOWHERE));
        return known->second;
    }

    std::optional<SkinnedMesh> Skinning::skin(const ecs::Entity& entity, const Handle<resources::Mesh> handle,
                                              const resources::ResourceManager& resources) {
        const auto* mesh = resources.get(handle);
        if (!mesh || mesh->skin.is_empty())
            return std::nullopt;
        const auto [body, pose] = animation::pose_above(entity);
        if (!pose || pose->joints.empty() || !resources.get(pose->rig))
            return std::nullopt;

        SkinnedMesh skinned{.body = body};
        const auto& places = places_of(handle, pose->rig, resources);
        for (std::size_t i = 0; i < places.size(); ++i) {
            if (places[i] >= pose->joints.size()) {
                skinned.joints.push_back(Matrix4::identity());
                continue;
            }
            const auto& place = pose->joints[places[i]];
            skinned.joints.push_back(place * mesh->skin.inverse_binds[i]);
            skinned.bounds.expand(mesh->skin.bounds[i].transformed(place));
        }
        return skinned;
    }
} // namespace star::scene
