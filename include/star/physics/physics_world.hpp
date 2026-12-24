#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/physics/collision_layers.hpp"
#include "star/physics/joint_desc.hpp"

namespace star::resources {
    struct Mesh;
    struct Terrain;
    class ResourceManager;
} // namespace star::resources

namespace star::physics {
    enum class MotionType {
        Static,
        Kinematic,
        Dynamic,
    };

    enum class ColliderShape {
        Box,
        Sphere,
        Capsule,
        Hull,
        Mesh,
        Ground,
    };

    using BodyHandle = u32;
    inline constexpr BodyHandle INVALID_BODY = 0xFFFFFFFFu;

    struct ColliderDesc {
        ColliderShape shape = ColliderShape::Box;
        Vector3 half_extents{0.5f, 0.5f, 0.5f};
        f32 radius = 0.5f;
        f32 half_height = 0.5f;
        Handle<resources::Mesh> mesh{};
        Vector3 mesh_scale{1.0f, 1.0f, 1.0f};
        Handle<resources::Terrain> terrain{};
        u32 terrain_revision{0};

        Vector3 position{};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        f32 friction = 0.5f;
        f32 restitution = 0.0f;

        [[nodiscard]] bool operator==(const ColliderDesc&) const = default;
    };

    struct BodyDesc {
        std::vector<ColliderDesc> colliders{ColliderDesc{}};

        Vector3 position{};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};

        MotionType motion = MotionType::Dynamic;
        bool locks_rotation = false;
        bool is_trigger = false;
        u8 layer = DEFAULT_LAYER;
        u64 owner = 0;
        u64 group = 0;
        f32 mass = 0.0f;
        f32 low_weight = 0.0f;

        [[nodiscard]] bool operator==(const BodyDesc&) const = default;
    };

    struct Contact {
        u64 first{0};
        u64 second{0};
        bool has_begun{true};
        bool is_trigger{false};
        Vector3 point;
        Vector3 normal;
        f32 speed{0.0f};
    };

    struct BodyHit {
        BodyHandle body{INVALID_BODY};
        u64 owner{0};
        Vector3 point;
        Vector3 normal;
        f32 distance{0.0f};
    };

    struct SolidBody {
        BodyHandle body{INVALID_BODY};
        AABB bounds;
        Vector3 position;
        Quaternion rotation;
    };

    struct QueryFilter {
        LayerMask layers{ALL_LAYERS};
        u64 ignored_group{0};
    };

    using CharacterHandle = u32;
    inline constexpr CharacterHandle NO_CHARACTER = 0;

    struct CharacterDesc {
        f32 radius{0.3f};
        f32 height{1.8f};
        f32 max_slope{50.0f};
        f32 mass{70.0f};
        f32 strength{100.0f};
        u8 layer{DEFAULT_LAYER};

        [[nodiscard]] bool operator==(const CharacterDesc&) const = default;
    };

    struct CharacterStep {
        Vector3 velocity;
        Vector3 gravity;
        f32 step_height{0.3f};
        f32 dt{0.0f};
    };

    struct CharacterPlace {
        Vector3 position;
        Vector3 ground_normal{0.0f, 1.0f, 0.0f};
        Vector3 ground_velocity;
        u64 ground{0};
        bool is_on_ground{false};
    };

    using VehicleHandle = u32;
    inline constexpr VehicleHandle NO_VEHICLE = 0;

    struct WheelDesc {
        Vector3 place;
        f32 radius{0.35f};
        f32 width{0.25f};
        f32 travel{0.3f};
        f32 stiffness{1.6f};
        f32 damping{0.5f};
        f32 steers{0.0f};
        f32 grip{1.0f};
        bool drives{true};
        bool has_hand_brake{false};

        [[nodiscard]] bool operator==(const WheelDesc&) const = default;
    };

    struct VehicleDesc {
        std::vector<WheelDesc> wheels;
        f32 torque{500.0f};
        f32 top_rpm{6000.0f};
        f32 brakes{1500.0f};
        f32 hand_brake{4000.0f};
        f32 sway_bar{1500.0f};
        f32 most_lean{180.0f};

        [[nodiscard]] bool operator==(const VehicleDesc&) const = default;
    };

    struct VehicleInput {
        f32 throttle{0.0f};
        f32 steer{0.0f};
        f32 brake{0.0f};
        f32 hand_brake{0.0f};
    };

    struct WheelReading {
        Vector3 position;
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        f32 slip{0.0f};
        bool is_on_ground{false};
    };

    struct VehicleReading {
        f32 speed{0.0f};
        f32 rpm{0.0f};
        i32 gear{0};
        std::vector<WheelReading> wheels;
    };

    struct FluidSurface {
        Vector3 point;
        Vector3 normal{0.0f, 1.0f, 0.0f};
    };

    struct Fluid {
        AABB bounds;
        f32 density{1000.0f};
        f32 drag{0.5f};
        Vector3 flow;
        std::function<FluidSurface(const Vector3& place)> surface_at;
    };

    class PhysicsWorld {
      public:
        explicit PhysicsWorld(const Vector3& gravity = {0.0f, -9.81f, 0.0f});
        ~PhysicsWorld();

        PhysicsWorld(const PhysicsWorld&) = delete;
        PhysicsWorld& operator=(const PhysicsWorld&) = delete;

        void use(const CollisionLayers& layers);
        void take_meshes_from(const resources::ResourceManager& resources);
        void forget_unused_meshes();

        void step(f32 dt);
        void float_bodies(const Fluid& fluid, f32 dt) const;
        [[nodiscard]] std::vector<Contact> take_contacts();
        void forget_contacts();

        [[nodiscard]] BodyHandle create_body(const BodyDesc& desc) const;
        void remove_body(BodyHandle handle) const;

        [[nodiscard]] bool body_transform(BodyHandle handle, Vector3& out_position, Quaternion& out_rotation) const;
        void set_body_transform(BodyHandle handle, const Vector3& position, const Quaternion& rotation) const;
        void carry_body(BodyHandle handle, const Vector3& position, const Quaternion& rotation, f32 dt) const;

        [[nodiscard]] Vector3 linear_velocity(BodyHandle handle) const;
        void set_linear_velocity(BodyHandle handle, const Vector3& velocity) const;
        void apply_impulse(BodyHandle handle, const Vector3& impulse) const;
        void apply_impulse_at(BodyHandle handle, const Vector3& impulse, const Vector3& point) const;
        void apply_force(BodyHandle handle, const Vector3& force) const;
        [[nodiscard]] Vector3 angular_velocity(BodyHandle handle) const;
        void set_angular_velocity(BodyHandle handle, const Vector3& velocity) const;

        [[nodiscard]] JointHandle create_joint(const JointDesc& desc, BodyHandle other, BodyHandle body);
        void remove_joint(JointHandle handle);
        void drive_joint(JointHandle handle, const JointDrive& drive);
        [[nodiscard]] JointHandle hold_body(BodyHandle body);
        void drive_hold(JointHandle handle, const Hold& hold);
        [[nodiscard]] JointReading read_joint(JointHandle handle, f32 dt) const;

        [[nodiscard]] VehicleHandle create_vehicle(const VehicleDesc& desc, BodyHandle body);
        void remove_vehicle(VehicleHandle handle) const;
        void drive_vehicle(VehicleHandle handle, const VehicleInput& input) const;
        [[nodiscard]] VehicleReading read_vehicle(VehicleHandle handle) const;

        [[nodiscard]] CharacterHandle create_character(const CharacterDesc& desc, const Vector3& position, u64 owner);
        void remove_character(CharacterHandle handle);
        [[nodiscard]] bool reshape_character(CharacterHandle handle, const CharacterDesc& desc);
        void place_character(CharacterHandle handle, const Vector3& position);
        [[nodiscard]] CharacterPlace character_place(CharacterHandle handle) const;
        [[nodiscard]] CharacterPlace move_character(CharacterHandle handle, const CharacterStep& step);

        [[nodiscard]] std::optional<BodyHit> raycast(const Ray& ray, f32 max_distance,
                                                     const QueryFilter& filter = {}) const;
        [[nodiscard]] std::optional<BodyHit> sweep(const ColliderDesc& volume, const Vector3& way,
                                                   const QueryFilter& filter = {}) const;
        [[nodiscard]] std::vector<SolidBody> solid_bodies() const;
        [[nodiscard]] std::vector<Vector3> triangles_in(const AABB& box, std::span<const BodyHandle> bodies) const;
        [[nodiscard]] std::vector<u64> overlap(const ColliderDesc& volume, const QueryFilter& filter = {}) const;

      private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
} // namespace star::physics
