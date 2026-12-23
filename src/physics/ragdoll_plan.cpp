#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <span>

#include "star/physics/ragdolls.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/rig/rig.hpp"

namespace star::physics {
    constexpr f32 SHORTEST_BONE = 0.05f;
    constexpr f32 LIGHTEST_SHARE = 0.02f;
    constexpr f32 LEFT_OUT = 0.03f;

    static Vector3 place_of(const Matrix4& matrix) {
        return {matrix[3].x, matrix[3].y, matrix[3].z};
    }

    static Vector3 across(const Vector3& axis) {
        return axis.cross(std::abs(axis.y) < 0.9f ? Vector3::up() : Vector3::right()).normalized();
    }

    static Quaternion standing_along(const Vector3& axis) {
        return Quaternion::looking_along(axis) * Quaternion::from_euler(radians(-90.0f), 0.0f, 0.0f);
    }

    static std::vector<std::optional<u32>> main_children(const resources::Rig& rig, const std::vector<Matrix4>& rest) {
        std::vector<u32> below(rig.joints.size(), 1);
        for (std::size_t i = rig.joints.size(); i-- > 0;)
            if (const i32 parent = rig.joints[i].parent; parent >= 0)
                below[static_cast<std::size_t>(parent)] += below[i];
        std::vector<std::optional<u32>> main(rig.joints.size());
        for (u32 i = 0; i < rig.joints.size(); ++i) {
            const i32 parent = rig.joints[i].parent;
            if (parent < 0)
                continue;
            auto& chosen = main[static_cast<std::size_t>(parent)];
            const auto away = [&](const u32 joint) {
                return place_of(rest[joint]).distance_to(place_of(rest[static_cast<std::size_t>(parent)]));
            };
            if (!chosen || below[i] > below[*chosen] || (below[i] == below[*chosen] && away(i) > away(*chosen)))
                chosen = i;
        }
        return main;
    }

    static f32 size_of(const std::vector<Matrix4>& places) {
        AABB box = AABB::from_point(place_of(places.front()));
        for (const auto& place : places)
            box.expand(place_of(place));
        return box.half_extents().length() * 2.0f;
    }

    static std::vector<bool> skinned_joints(const resources::Rig& rig, const std::vector<PlacedMesh>& meshes,
                                            const resources::ResourceManager& resources) {
        std::vector<bool> skinned(rig.joints.size(), false);
        for (const auto& [handle, at] : meshes)
            if (const auto* mesh = resources.get(handle))
                for (const auto& name : mesh->skin.joints)
                    if (const auto joint = rig.joint(name))
                        skinned[*joint] = true;
        return skinned;
    }

    static std::vector<std::vector<Vector3>> skin_around(const resources::Rig& rig, const RagdollPlan& plan,
                                                         const std::vector<Matrix4>& rest,
                                                         const std::vector<PlacedMesh>& meshes,
                                                         const resources::ResourceManager& resources) {
        std::vector<std::vector<Vector3>> skin(plan.parts.size());
        for (const auto& [handle, at] : meshes) {
            const auto* mesh = resources.get(handle);
            if (!mesh || mesh->skin.is_empty())
                continue;
            std::vector<i32> parts;
            std::vector<Matrix4> into_part;
            for (std::size_t i = 0; i < mesh->skin.joints.size(); ++i) {
                const auto joint = rig.joint(mesh->skin.joints[i]);
                const i32 part = joint ? plan.part_of[*joint] : -1;
                parts.push_back(part);
                into_part.push_back(part < 0 ? Matrix4::identity()
                                             : rest[plan.parts[static_cast<std::size_t>(part)].joint].inversed() *
                                                   rest[*joint] * mesh->skin.inverse_binds[i]);
            }
            for (std::size_t i = 0; i < mesh->vertices.size(); ++i) {
                const auto& [joints, weights] = mesh->skin.vertices[i];
                const auto heaviest = static_cast<std::size_t>(std::ranges::max_element(weights) - weights.begin());
                const auto joint = static_cast<std::size_t>(joints[heaviest]);
                if (weights[heaviest] > 0 && parts[joint] >= 0)
                    skin[static_cast<std::size_t>(parts[joint])].push_back(
                        into_part[joint].transform_point(mesh->vertices[i].position));
            }
        }
        return skin;
    }

    static ColliderDesc capsule_in(std::span<const Vector3> skin, const Vector3& axis, const f32 length) {
        ColliderDesc capsule{.shape = ColliderShape::Capsule, .rotation = standing_along(axis), .friction = 0.7f};
        if (skin.size() < 8) {
            capsule.radius = length * 0.18f;
            capsule.half_height = std::max(length * 0.5f - capsule.radius, length * 0.05f);
            capsule.position = axis * (length * 0.5f);
            return capsule;
        }
        std::vector<f32> along;
        Vector3 middle{0.0f, 0.0f, 0.0f};
        for (const auto& point : skin) {
            along.push_back(point.dot(axis));
            middle += point;
        }
        middle = middle / static_cast<f32>(skin.size());
        middle = middle - axis * middle.dot(axis);
        f32 radius = 0.0f;
        for (const auto& point : skin)
            radius += (point - middle - axis * point.dot(axis)).length();
        capsule.radius = std::max(radius / static_cast<f32>(skin.size()), 1e-4f);
        std::ranges::sort(along);
        const auto skipped = static_cast<std::size_t>(static_cast<f32>(along.size()) * LEFT_OUT);
        const f32 low = along[skipped];
        const f32 high = along[along.size() - 1 - skipped];
        capsule.half_height = std::max((high - low) * 0.5f - capsule.radius, capsule.radius * 0.1f);
        capsule.position = middle + axis * ((low + high) * 0.5f);
        return capsule;
    }

    static Vector3 tip_of(const RagdollPlan& plan, const std::vector<Matrix4>& rest, const u32 part) {
        const auto& bone = plan.parts[part];
        return rest[bone.joint].transform_point(bone.axis * bone.length);
    }

    static std::vector<std::vector<u32>> chains_in(const RagdollPlan& plan) {
        const auto count = static_cast<u32>(plan.parts.size());
        std::vector<u32> children(count, 0);
        for (const auto& part : plan.parts)
            if (part.parent >= 0)
                ++children[static_cast<std::size_t>(part.parent)];
        std::vector<std::vector<u32>> chains;
        for (u32 tip = 1; tip < count; ++tip) {
            if (children[tip] != 0)
                continue;
            std::vector chain{tip};
            for (i32 above = plan.parts[tip].parent; above > 0 && children[static_cast<std::size_t>(above)] == 1;
                 above = plan.parts[static_cast<std::size_t>(above)].parent)
                chain.push_back(static_cast<u32>(above));
            std::ranges::reverse(chain);
            chains.push_back(std::move(chain));
        }
        return chains;
    }

    static void find_limbs(RagdollPlan& plan, const std::vector<Matrix4>& rest) {
        const auto place = [&](const u32 part) { return place_of(rest[plan.parts[part].joint]); };
        const auto chains = chains_in(plan);
        f32 lowest = place(0).y;
        f32 highest = lowest;
        for (const auto& chain : chains) {
            const f32 y = tip_of(plan, rest, chain.back()).y;
            lowest = std::min(lowest, y);
            highest = std::max(highest, y);
        }
        const f32 height = highest - lowest;
        Vector3 toes{0.0f, 0.0f, 0.0f};
        for (const auto& chain : chains) {
            if (chain.size() < 2)
                continue;
            const auto tip = tip_of(plan, rest, chain.back());
            const auto start = place(chain.front());
            const auto way = tip - start;
            if (tip.y < lowest + height * 0.15f && start.y > lowest + height * 0.25f) {
                const auto end = chain.size() > 2 ? place(chain[2]) : tip;
                toes += tip - end;
                const auto& last = plan.parts[chain[std::min<std::size_t>(chain.size() - 1, 2)]];
                const f32 sole = last.capsule.radius * std::abs(rest[last.joint].decompose().scale.x);
                plan.ankle = std::max({plan.ankle, end.y - lowest, sole});
                plan.legs.push_back(chain);
            } else if (start.y > place(0).y + height * 0.12f && way.y < std::hypot(way.x, way.z))
                plan.arms.push_back(chain);
        }
        const auto root = rest[plan.parts[0].joint].decompose();
        toes.y = 0.0f;
        plan.forward = root.rotation.inverse() * (toes.length() > 1e-4f ? toes.normalized() : Vector3::back());
        plan.hips = place(0).y - lowest;
        plan.size = std::max(std::abs(root.scale.x), 1e-6f);
    }

    RagdollPlan plan_ragdoll(const resources::Rig& rig, const std::vector<PlacedMesh>& meshes,
                             const resources::ResourceManager& resources) {
        RagdollPlan plan;
        plan.part_of.assign(rig.joints.size(), -1);
        if (rig.joints.empty())
            return plan;
        const auto rest = rig.place(rig.rest_pose());
        const auto main = main_children(rig, rest);
        const auto skinned = skinned_joints(rig, meshes, resources);
        const f32 shortest = size_of(rest) * SHORTEST_BONE;
        const auto length_of = [&](const u32 joint) {
            return main[joint] ? place_of(rest[joint]).distance_to(place_of(rest[*main[joint]])) : 0.0f;
        };

        for (u32 joint = 0; joint < rig.joints.size(); ++joint) {
            const i32 above = rig.joints[joint].parent;
            const i32 parent = above >= 0 ? plan.part_of[static_cast<std::size_t>(above)] : -1;
            if (plan.parts.empty() ? !skinned[joint] || !main[joint] : parent < 0 || length_of(joint) < shortest) {
                plan.part_of[joint] = plan.parts.empty() ? -1 : std::max(parent, 0);
                continue;
            }
            plan.part_of[joint] = static_cast<i32>(plan.parts.size());
            RagdollPart part{.joint = joint, .parent = parent};
            const auto into = rest[joint].inversed();
            const auto way = into.transform_point(place_of(rest[*main[joint]]));
            part.axis = way.length() > 1e-6f ? way.normalized() : Vector3::up();
            part.side = across(part.axis);
            part.axis_in_parent = part.axis;
            part.side_in_parent = part.side;
            if (parent >= 0) {
                const auto turn =
                    rest[plan.parts[static_cast<std::size_t>(parent)].joint].decompose().rotation.inverse() *
                    rest[joint].decompose().rotation;
                part.axis_in_parent = turn * part.axis;
                part.side_in_parent = turn * part.side;
            }
            plan.parts.push_back(part);
        }

        const auto skin = skin_around(rig, plan, rest, meshes, resources);
        f32 total = 0.0f;
        for (std::size_t i = 0; i < plan.parts.size(); ++i) {
            auto& part = plan.parts[i];
            const auto scale = rest[part.joint].decompose().scale;
            const f32 length = length_of(part.joint) / std::max(std::abs(scale.x), 1e-6f);
            part.capsule = capsule_in(skin[i], part.axis, length);
            part.length = length;
            const f32 size = std::max(std::abs(scale.x), 1e-6f);
            part.share = size * size * size * part.capsule.radius * part.capsule.radius *
                         (2.0f * part.capsule.half_height + 1.333f * part.capsule.radius);
            total += part.share;
        }
        for (auto& part : plan.parts)
            part.share = std::max(part.share / std::max(total, 1e-12f), LIGHTEST_SHARE);
        if (!plan.parts.empty())
            find_limbs(plan, rest);
        return plan;
    }

    ColliderDesc capsule_around(const RagdollPart& part, const Vector3& scale, const f32 thickness) {
        const f32 size = (std::abs(scale.x) + std::abs(scale.y) + std::abs(scale.z)) / 3.0f;
        auto capsule = part.capsule;
        capsule.radius *= size * thickness;
        capsule.half_height *= size;
        capsule.position = capsule.position * size;
        return capsule;
    }
} // namespace star::physics
