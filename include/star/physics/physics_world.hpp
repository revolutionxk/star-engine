#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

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
    };

    using BodyHandle = u32;
    inline constexpr BodyHandle INVALID_BODY = 0xFFFFFFFFu;

    struct BodyDesc {
        ColliderShape shape = ColliderShape::Box;
        Vector3 half_extents{0.5f, 0.5f, 0.5f};
        f32 radius = 0.5f;
        f32 half_height = 0.5f;

        Vector3 position{};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};

        MotionType motion = MotionType::Dynamic;
        f32 friction = 0.2f;
        f32 restitution = 0.0f;
        bool locks_rotation = false;
        bool is_trigger = false;
        u64 owner = 0;

        [[nodiscard]] bool operator==(const BodyDesc&) const = default;
    };

    struct Contact {
        u64 first{0};
        u64 second{0};
        bool has_begun{true};
        bool is_trigger{false};
        Vector3 point;
        Vector3 normal;
    };

    struct BodyHit {
        BodyHandle body{INVALID_BODY};
        Vector3 normal;
        f32 distance{0.0f};
    };

    class PhysicsWorld {
      public:
        explicit PhysicsWorld(const Vector3& gravity = {0.0f, -9.81f, 0.0f});
        ~PhysicsWorld();

        PhysicsWorld(const PhysicsWorld&) = delete;
        PhysicsWorld& operator=(const PhysicsWorld&) = delete;

        void step(f32 dt);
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
        void apply_force(BodyHandle handle, const Vector3& force) const;
        [[nodiscard]] Vector3 angular_velocity(BodyHandle handle) const;
        void set_angular_velocity(BodyHandle handle, const Vector3& velocity) const;

        [[nodiscard]] std::optional<BodyHit> raycast(const Ray& ray, f32 max_distance,
                                                     BodyHandle ignored = INVALID_BODY) const;

      private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
} // namespace star::physics
