#pragma once

#include <functional>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include "star/ecs/raycast.hpp"
#include "star/ecs/world.hpp"
#include "star/math/math.hpp"
#include "star/physics/body_shape.hpp"
#include "star/physics/character_motion.hpp"
#include "star/physics/joint_keeper.hpp"
#include "star/physics/physics_world.hpp"
#include "star/physics/ragdolls.hpp"
#include "star/physics/vehicle_keeper.hpp"

namespace star::physics {
    struct QueryOptions {
        ecs::Entity ignored;
        LayerMask layers{ALL_LAYERS};
    };

    class PhysicsSystem {
      public:
        explicit PhysicsSystem(const Vector3& gravity = {0.0f, -9.81f, 0.0f});

        void use(const CollisionLayers& layers) {
            m_world.use(layers);
        }

        void take_meshes_from(const resources::ResourceManager& resources, MeshFinder find_meshes);
        void take_grounds_from(GroundFinder find_grounds);

        void update(ecs::World& world, f32 fixed_dt);
        void settle(ecs::World& world);
        void track(const ecs::World& world);
        void blend(ecs::World& world, f32 alpha);
        void reset();

        [[nodiscard]] BodyHandle body_of(const ecs::Entity& entity);

        [[nodiscard]] const PhysicsWorld& bodies() const noexcept {
            return m_world;
        }

        [[nodiscard]] std::vector<Contact> take_contacts() {
            return m_world.take_contacts();
        }

        [[nodiscard]] Ragdolls& ragdolls() noexcept {
            return m_ragdolls;
        }

        [[nodiscard]] std::vector<ecs::Entity> take_broken_joints() {
            return m_joints.take_broken();
        }

        [[nodiscard]] std::optional<ecs::RaycastHit> raycast(const ecs::World& world, const Ray& ray,
                                                             f32 max_distance = DEFAULT_REACH,
                                                             const QueryOptions& options = {}) const;
        [[nodiscard]] std::optional<ecs::RaycastHit> sweep(const ecs::World& world, const ColliderDesc& volume,
                                                           const Vector3& way, const QueryOptions& options = {}) const;
        [[nodiscard]] std::vector<ecs::Entity> overlap(const ecs::World& world, const ColliderDesc& volume,
                                                       const QueryOptions& options = {}) const;

      private:
        static constexpr f32 DEFAULT_REACH = 1000.0f;

        struct Pose {
            Vector3 position{};
            Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};

            [[nodiscard]] static Pose of(const ecs::Entity& entity);
            [[nodiscard]] bool is_exactly(const Pose& other) const noexcept;
        };

        enum class Share : u8 {
            Whole,
            Trigger,
            Ground,
            Scattered
        };

        struct BodyKey {
            u64 entity{0};
            Share share{Share::Whole};

            [[nodiscard]] bool operator==(const BodyKey&) const = default;
        };

        struct BodyKeyHash {
            [[nodiscard]] std::size_t operator()(const BodyKey& key) const noexcept {
                return std::hash<u64>{}(key.entity << 2 | static_cast<u64>(key.share));
            }
        };

        struct BodyState {
            BodyHandle body{INVALID_BODY};
            BodyDesc made_from;
            std::shared_ptr<const std::vector<ColliderDesc>> ground;
            Pose previous;
            Pose current;
            Pose shown;
            bool follows_entity{false};
            bool has_moved{false};
            bool is_present{true};
        };

        struct Part {
            u64 owner{0};
            bool is_trigger{false};
            ecs::Entity collider;
        };

        void sync_bodies(const ecs::World& world);
        void sync_joints(ecs::World& world);
        [[nodiscard]] BodyHandle own_body_of(const ecs::Entity& entity) const;
        void keep_body(const BodyKey& key, const ecs::Entity& owner, std::span<const Part> parts);
        void make_body(BodyState& state, const ecs::Entity& owner, const Pose& pose) const;
        void follow_entities(const ecs::World& world, f32 dt);
        void accept_moves(const ecs::World& world, bool are_smooth);
        void show(const ecs::World& world, f32 alpha);
        void move_waters(ecs::World& world, f32 dt);

        Vector3 m_gravity;
        PhysicsWorld m_world;
        CharacterMotion m_characters{m_world};
        JointKeeper m_joints{m_world};
        VehicleKeeper m_vehicles{m_world};
        Ragdolls m_ragdolls{m_world};
        MeshFinder m_find_meshes;
        GroundFinder m_find_grounds;
        std::unordered_map<BodyKey, BodyState, BodyKeyHash> m_bodies;
        std::vector<Part> m_parts;
        BodyDesc m_wanted;
        f32 m_last_step{0.0f};
    };
} // namespace star::physics
