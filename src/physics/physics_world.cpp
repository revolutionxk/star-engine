#include "star/physics/physics_world.hpp"

#include <algorithm>
#include <map>
#include <mutex>
#include <ranges>
#include <thread>
#include <type_traits>
#include <utility>

// clang-format off
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>
// clang-format on

using namespace JPH;

namespace star::physics {
    namespace object_layers {
        static constexpr ObjectLayer NON_MOVING = 0;
        static constexpr ObjectLayer MOVING = 1;
        static constexpr ObjectLayer COUNT = 2;
    } // namespace object_layers

    namespace broad_phase_layers {
        static constexpr BroadPhaseLayer NON_MOVING{0};
        static constexpr BroadPhaseLayer MOVING{1};
        static constexpr uint COUNT = 2;
    } // namespace broad_phase_layers

    class BroadPhaseMapping final : public BroadPhaseLayerInterface {
      public:
        uint GetNumBroadPhaseLayers() const override {
            return broad_phase_layers::COUNT;
        }

        BroadPhaseLayer GetBroadPhaseLayer(const ObjectLayer layer) const override {
            return layer == object_layers::NON_MOVING ? broad_phase_layers::NON_MOVING : broad_phase_layers::MOVING;
        }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
        const char* GetBroadPhaseLayerName(BroadPhaseLayer) const override {
            return "PhysicsLayer";
        }
#endif
    };

    class ObjectVsBroadPhaseFilter final : public ObjectVsBroadPhaseLayerFilter {
      public:
        bool ShouldCollide(const ObjectLayer object, const BroadPhaseLayer broad_phase) const override {
            if (object == object_layers::NON_MOVING)
                return broad_phase == broad_phase_layers::MOVING;
            return true;
        }
    };

    class ObjectLayerFilter final : public ObjectLayerPairFilter {
      public:
        bool ShouldCollide(const ObjectLayer a, const ObjectLayer b) const override {
            if (a == object_layers::NON_MOVING)
                return b == object_layers::MOVING;
            return true;
        }
    };

    class SolidBodyFilter final : public BodyFilter {
      public:
        explicit SolidBodyFilter(const BodyID& ignored) : m_ignored(ignored) {}

        bool ShouldCollide(const BodyID& body) const override {
            return body != m_ignored;
        }

        bool ShouldCollideLocked(const Body& body) const override {
            return !body.IsSensor();
        }

      private:
        BodyID m_ignored;
    };

    class JoltInitGuard {
      public:
        JoltInitGuard() {
            if (s_refcount++ == 0) {
                RegisterDefaultAllocator();
                Factory::sInstance = new Factory();
                RegisterTypes();
            }
        }

        ~JoltInitGuard() {
            if (--s_refcount == 0) {
                UnregisterTypes();
                delete Factory::sInstance;
                Factory::sInstance = nullptr;
            }
        }

      private:
        static inline int s_refcount = 0;
    };

    class ContactLog final : public ContactListener {
      public:
        void OnContactAdded(const Body& first, const Body& second, const ContactManifold& manifold,
                            ContactSettings&) override {
            const RVec3 point = manifold.GetWorldSpaceContactPointOn1(0);
            const Vec3 normal = manifold.mWorldSpaceNormal;
            const std::lock_guard lock{m_mutex};
            m_added.push_back({{first.GetID(), second.GetID()},
                               {.first = first.GetUserData(),
                                .second = second.GetUserData(),
                                .is_trigger = first.IsSensor() || second.IsSensor(),
                                .point = {static_cast<f32>(point.GetX()), static_cast<f32>(point.GetY()),
                                          static_cast<f32>(point.GetZ())},
                                .normal = {normal.GetX(), normal.GetY(), normal.GetZ()}}});
        }

        void OnContactRemoved(const SubShapeIDPair& pair) override {
            const std::lock_guard lock{m_mutex};
            m_removed.push_back({pair.GetBody1ID(), pair.GetBody2ID()});
        }

        void collect(const BodyInterface& bodies) {
            for (auto& state : m_touching | std::views::values)
                state.was_seen = false;
            for (auto& [pair, contact] : m_added) {
                const auto [state, is_new] = m_touching.try_emplace(pair, Touch{.contact = contact});
                state->second.shapes = state->second.is_asleep ? 1 : state->second.shapes + 1;
                state->second.is_asleep = false;
                state->second.was_seen = true;
                if (is_new)
                    m_events.push_back(contact);
            }
            for (const auto& pair : m_removed) {
                const auto state = m_touching.find(pair);
                if (state == m_touching.end() || --state->second.shapes > 0)
                    continue;
                if (is_resting(bodies, pair))
                    state->second = {.contact = state->second.contact, .is_asleep = true, .was_seen = true};
                else
                    end(state);
            }
            for (auto state = m_touching.begin(); state != m_touching.end();) {
                const auto current = state++;
                auto& touch = current->second;
                if (!touch.is_asleep || touch.was_seen)
                    continue;
                touch.steps_awake = is_resting(bodies, current->first) ? 0 : touch.steps_awake + 1;
                if (touch.steps_awake > STEPS_TO_FIND_CONTACTS)
                    end(current);
            }
            m_added.clear();
            m_removed.clear();
        }

        void forget() {
            m_added.clear();
            m_removed.clear();
            m_touching.clear();
            m_events.clear();
        }

        [[nodiscard]] std::vector<Contact> take() {
            return std::exchange(m_events, {});
        }

      private:
        static constexpr u32 STEPS_TO_FIND_CONTACTS = 1;

        using Pair = std::pair<BodyID, BodyID>;

        struct Touch {
            Contact contact;
            i32 shapes{0};
            u32 steps_awake{0};
            bool is_asleep{false};
            bool was_seen{true};
        };

        [[nodiscard]] static bool is_resting(const BodyInterface& bodies, const Pair& pair) {
            return bodies.IsAdded(pair.first) && bodies.IsAdded(pair.second) && !bodies.IsActive(pair.first) &&
                   !bodies.IsActive(pair.second);
        }

        void end(const std::map<Pair, Touch>::iterator state) {
            auto contact = state->second.contact;
            contact.has_begun = false;
            m_events.push_back(contact);
            m_touching.erase(state);
        }

        std::mutex m_mutex;
        std::vector<std::pair<Pair, Contact>> m_added;
        std::vector<Pair> m_removed;
        std::map<Pair, Touch> m_touching;
        std::vector<Contact> m_events;
    };

    struct PhysicsWorld::Impl {
        JoltInitGuard jolt_guard;

        BroadPhaseMapping broad_phase_mapping;
        ObjectVsBroadPhaseFilter object_vs_broad_phase_filter;
        ObjectLayerFilter object_layer_filter;

        TempAllocatorImpl temp_allocator{32 * 1024 * 1024};
        JobSystemThreadPool job_system{cMaxPhysicsJobs, cMaxPhysicsBarriers,
                                       std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 1)};
        PhysicsSystem physics_system;
        ContactLog contacts;

        explicit Impl(const math::Vector3& gravity) {
            constexpr uint max_bodies = 65536;
            constexpr uint num_body_mutexes = 0;
            constexpr uint max_body_pairs = 65536;
            constexpr uint max_contact_constraints = 10240;

            physics_system.Init(max_bodies, num_body_mutexes, max_body_pairs, max_contact_constraints,
                                broad_phase_mapping, object_vs_broad_phase_filter, object_layer_filter);
            physics_system.SetGravity(Vec3(gravity.x, gravity.y, gravity.z));
            physics_system.SetContactListener(&contacts);
        }

        void wake_neighbours(const BodyID& id) {
            constexpr f32 contact_margin = 0.05f;
            BodyInterface& bodies = physics_system.GetBodyInterface();
            AABox bounds = bodies.GetTransformedShape(id).GetWorldSpaceBounds();
            bounds.ExpandBy(Vec3::sReplicate(contact_margin));
            bodies.ActivateBodiesInAABox(bounds, {}, {});
        }
    };

    PhysicsWorld::PhysicsWorld(const Vector3& gravity) : m_impl(std::make_unique<Impl>(gravity)) {}

    PhysicsWorld::~PhysicsWorld() = default;

    void PhysicsWorld::step(const f32 dt) {
        constexpr int collision_steps = 1;
        m_impl->physics_system.Update(dt, collision_steps, &m_impl->temp_allocator, &m_impl->job_system);
        m_impl->contacts.collect(m_impl->physics_system.GetBodyInterface());
    }

    void PhysicsWorld::forget_contacts() {
        m_impl->contacts.forget();
    }

    std::vector<Contact> PhysicsWorld::take_contacts() {
        return m_impl->contacts.take();
    }

    BodyHandle PhysicsWorld::create_body(const BodyDesc& desc) const {
        RefConst<Shape> shape;
        if (desc.shape == ColliderShape::Sphere)
            shape = new SphereShape(desc.radius);
        else if (desc.shape == ColliderShape::Capsule)
            shape = new CapsuleShape(desc.half_height, desc.radius);
        else
            shape = new BoxShape(Vec3(desc.half_extents.x, desc.half_extents.y, desc.half_extents.z));

        EMotionType motion = EMotionType::Dynamic;
        switch (desc.motion) {
            case MotionType::Static:
                motion = EMotionType::Static;
                break;
            case MotionType::Kinematic:
                motion = EMotionType::Kinematic;
                break;
            case MotionType::Dynamic:
                motion = EMotionType::Dynamic;
                break;
        }

        const ObjectLayer layer = desc.motion == MotionType::Static ? object_layers::NON_MOVING : object_layers::MOVING;

        BodyCreationSettings settings(shape, RVec3(desc.position.x, desc.position.y, desc.position.z),
                                      Quat(desc.rotation.x, desc.rotation.y, desc.rotation.z, desc.rotation.w), motion,
                                      layer);
        settings.mFriction = desc.friction;
        settings.mRestitution = desc.restitution;
        settings.mIsSensor = desc.is_trigger;
        settings.mCollideKinematicVsNonDynamic = desc.is_trigger;
        settings.mUserData = desc.owner;
        if (desc.locks_rotation)
            settings.mAllowedDOFs =
                EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY | EAllowedDOFs::TranslationZ;

        BodyInterface& bodies = m_impl->physics_system.GetBodyInterface();
        const BodyID id = bodies.CreateAndAddBody(settings, motion == EMotionType::Static ? EActivation::DontActivate
                                                                                          : EActivation::Activate);
        return id.GetIndexAndSequenceNumber();
    }

    void PhysicsWorld::remove_body(const BodyHandle handle) const {
        if (handle == INVALID_BODY)
            return;
        const BodyID id(handle);
        m_impl->wake_neighbours(id);
        BodyInterface& bodies = m_impl->physics_system.GetBodyInterface();
        bodies.RemoveBody(id);
        bodies.DestroyBody(id);
    }

    bool PhysicsWorld::body_transform(const BodyHandle handle, Vector3& out_position, Quaternion& out_rotation) const {
        if (handle == INVALID_BODY)
            return false;

        const BodyID id(handle);
        const BodyInterface& bodies = m_impl->physics_system.GetBodyInterface();
        const RVec3 position = bodies.GetPosition(id);
        const Quat rotation = bodies.GetRotation(id);

        out_position = {position.GetX(), position.GetY(), position.GetZ()};
        out_rotation = {rotation.GetX(), rotation.GetY(), rotation.GetZ(), rotation.GetW()};
        return true;
    }

    void PhysicsWorld::set_body_transform(const BodyHandle handle, const Vector3& position,
                                          const Quaternion& rotation) const {
        if (handle == INVALID_BODY)
            return;
        m_impl->wake_neighbours(BodyID(handle));
        BodyInterface& bodies = m_impl->physics_system.GetBodyInterface();
        bodies.SetPositionAndRotation(BodyID(handle), RVec3(position.x, position.y, position.z),
                                      Quat(rotation.x, rotation.y, rotation.z, rotation.w), EActivation::Activate);
    }

    void PhysicsWorld::carry_body(const BodyHandle handle, const Vector3& position, const Quaternion& rotation,
                                  const f32 dt) const {
        if (handle != INVALID_BODY)
            m_impl->physics_system.GetBodyInterface().MoveKinematic(
                BodyID(handle), RVec3(position.x, position.y, position.z),
                Quat(rotation.x, rotation.y, rotation.z, rotation.w), dt);
    }

    Vector3 PhysicsWorld::linear_velocity(const BodyHandle handle) const {
        if (handle == INVALID_BODY)
            return {};
        const Vec3 velocity = m_impl->physics_system.GetBodyInterface().GetLinearVelocity(BodyID(handle));
        return {velocity.GetX(), velocity.GetY(), velocity.GetZ()};
    }

    void PhysicsWorld::set_linear_velocity(const BodyHandle handle, const Vector3& velocity) const {
        if (handle == INVALID_BODY)
            return;
        m_impl->physics_system.GetBodyInterface().SetLinearVelocity(BodyID(handle),
                                                                    Vec3(velocity.x, velocity.y, velocity.z));
    }

    void PhysicsWorld::apply_impulse(const BodyHandle handle, const Vector3& impulse) const {
        if (handle == INVALID_BODY)
            return;
        m_impl->physics_system.GetBodyInterface().AddImpulse(BodyID(handle), Vec3(impulse.x, impulse.y, impulse.z));
    }

    void PhysicsWorld::apply_force(const BodyHandle handle, const Vector3& force) const {
        if (handle == INVALID_BODY)
            return;
        m_impl->physics_system.GetBodyInterface().AddForce(BodyID(handle), Vec3(force.x, force.y, force.z));
    }

    Vector3 PhysicsWorld::angular_velocity(const BodyHandle handle) const {
        if (handle == INVALID_BODY)
            return {};
        const Vec3 velocity = m_impl->physics_system.GetBodyInterface().GetAngularVelocity(BodyID(handle));
        return {velocity.GetX(), velocity.GetY(), velocity.GetZ()};
    }

    void PhysicsWorld::set_angular_velocity(const BodyHandle handle, const Vector3& velocity) const {
        if (handle == INVALID_BODY)
            return;
        m_impl->physics_system.GetBodyInterface().SetAngularVelocity(BodyID(handle),
                                                                     Vec3(velocity.x, velocity.y, velocity.z));
    }

    std::optional<BodyHit> PhysicsWorld::raycast(const Ray& ray, const f32 max_distance,
                                                 const BodyHandle ignored) const {
        const auto way = ray.direction * max_distance;
        const RRayCast cast{RVec3(ray.origin.x, ray.origin.y, ray.origin.z), Vec3(way.x, way.y, way.z)};
        RayCastResult hit;
        const SolidBodyFilter filter{BodyID{ignored}};
        if (!m_impl->physics_system.GetNarrowPhaseQuery().CastRay(cast, hit, {}, {}, filter))
            return std::nullopt;

        const auto shape = m_impl->physics_system.GetBodyInterface().GetTransformedShape(hit.mBodyID);
        const Vec3 normal = shape.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, cast.GetPointOnRay(hit.mFraction));
        return BodyHit{.body = hit.mBodyID.GetIndexAndSequenceNumber(),
                       .normal = {normal.GetX(), normal.GetY(), normal.GetZ()},
                       .distance = hit.mFraction * max_distance};
    }
} // namespace star::physics
