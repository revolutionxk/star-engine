#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"
#include "star/physics/body_shape.hpp"
#include "star/physics/components/ragdoll.hpp"
#include "star/physics/physics_world.hpp"
#include "star/physics/ragdoll_reflexes.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    class ResourceManager;
    struct Rig;
} // namespace star::resources

namespace star::physics {
    struct RagdollPart {
        u32 joint{0};
        i32 parent{-1};
        Vector3 axis{0.0f, 1.0f, 0.0f};
        Vector3 axis_in_parent{0.0f, 1.0f, 0.0f};
        Vector3 side{1.0f, 0.0f, 0.0f};
        Vector3 side_in_parent{1.0f, 0.0f, 0.0f};
        ColliderDesc capsule;
        f32 length{0.0f};
        f32 share{0.0f};
    };

    struct RagdollPlan {
        std::vector<RagdollPart> parts;
        std::vector<i32> part_of;
        std::vector<std::vector<u32>> legs;
        std::vector<std::vector<u32>> arms;
        Vector3 forward{0.0f, 0.0f, 1.0f};
        f32 hips{0.0f};
        f32 ankle{0.0f};
        f32 size{1.0f};
    };

    [[nodiscard]] RagdollPlan plan_ragdoll(const resources::Rig& rig, const std::vector<PlacedMesh>& meshes,
                                           const resources::ResourceManager& resources);
    [[nodiscard]] ColliderDesc capsule_around(const RagdollPart& part, const Vector3& scale, f32 thickness);

    class Ragdolls {
      public:
        explicit Ragdolls(PhysicsWorld& bodies) : m_bodies(bodies) {}

        void take_meshes_from(const resources::ResourceManager& resources, MeshFinder find_meshes);
        void act(f32 dt);
        void remember();
        void pose(const ecs::Entity& entity, const resources::Rig& rig, std::vector<Matrix4>& joints, f32 delta_time,
                  f32 alpha);
        void push(const ecs::Entity& entity, const Vector3& impulse, const Vector3& point);
        void forget_missing(const ecs::World& world);
        void reset();

      private:
        using Place = math::Placement<f32>;
        using Bone = RagdollBone;

        struct Push {
            Vector3 impulse;
            Vector3 point;
        };

        struct Doll {
            const resources::Rig* rig{nullptr};
            std::shared_ptr<const RagdollPlan> plan;
            std::vector<Bone> bones;
            std::vector<Place> wanted;
            components::Ragdoll settings;
            RagdollReflexes reflexes;
            u64 group{0};
            f32 floor{0.0f};
            std::vector<Matrix4> animated;
            std::vector<Matrix4> shown;
            std::vector<Push> pushes;
            f32 recovering{0.0f};
            f32 share{0.0f};
            Vector3 place;
        };

        void fall(const ecs::Entity& entity, const components::Ragdoll& ragdoll, Doll& doll,
                  const std::vector<Matrix4>& joints, f32 delta_time);
        [[nodiscard]] static RagdollBody body_of(const Doll& doll);
        void go_along(const ecs::Entity& entity, Doll& doll) const;
        void notice_jumps(const ecs::Entity& entity, Doll& doll, f32 delta_time);
        void take_pushes(Doll& doll);
        [[nodiscard]] static std::vector<Matrix4> pose_of_bodies(const Doll& doll, const std::vector<Matrix4>& joints,
                                                                 f32 alpha);
        void let_go(Doll& doll);

        PhysicsWorld& m_bodies;
        const resources::ResourceManager* m_resources{nullptr};
        MeshFinder m_find_meshes;
        std::unordered_map<u64, Doll> m_dolls;
    };
} // namespace star::physics
