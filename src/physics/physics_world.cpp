#include "jolt_world.hpp"

namespace star::physics {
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

    void PhysicsWorld::take_meshes_from(const resources::ResourceManager& resources) {
        m_impl->shapes.take_meshes_from(resources);
    }

    void PhysicsWorld::forget_unused_meshes() {
        m_impl->shapes.forget_unused();
    }

    BodyHandle PhysicsWorld::create_body(const BodyDesc& desc) const {
        const auto shape = m_impl->shapes.whole(desc.colliders, desc.motion != MotionType::Dynamic && !desc.is_trigger);
        if (!shape)
            return INVALID_BODY;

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
        settings.mFriction = desc.colliders.front().friction;
        settings.mRestitution = desc.colliders.front().restitution;
        settings.mIsSensor = desc.is_trigger;
        settings.mCollideKinematicVsNonDynamic = desc.is_trigger;
        settings.mUserData = desc.owner;
        settings.mCollisionGroup = group_of(desc.group);
        if (shape->MustBeStatic()) {
            settings.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
            settings.mMassPropertiesOverride = {1.0f, Mat44::sIdentity()};
        }
        if (desc.locks_rotation)
            settings.mAllowedDOFs =
                EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY | EAllowedDOFs::TranslationZ;

        BodyInterface& bodies = m_impl->physics_system.GetBodyInterface();
        const BodyID id = bodies.CreateAndAddBody(settings, motion == EMotionType::Static ? EActivation::DontActivate
                                                                                          : EActivation::Activate);
        if (desc.colliders.size() > 1) {
            std::vector<Surface> surfaces;
            for (const auto& collider : desc.colliders)
                surfaces.push_back({collider.friction, collider.restitution});
            m_impl->surfaces.keep(id, std::move(surfaces));
        }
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
        m_impl->surfaces.forget(id);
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
                                                 const u64 ignored_group) const {
        const auto way = ray.direction * max_distance;
        const RRayCast cast{RVec3(ray.origin.x, ray.origin.y, ray.origin.z), Vec3(way.x, way.y, way.z)};
        RayCastResult hit;
        const SolidOtherGroups filter{ignored_group};
        if (!m_impl->physics_system.GetNarrowPhaseQuery().CastRay(cast, hit, {}, {}, filter))
            return std::nullopt;

        const auto shape = m_impl->physics_system.GetBodyInterface().GetTransformedShape(hit.mBodyID);
        const Vec3 normal = shape.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, cast.GetPointOnRay(hit.mFraction));
        return BodyHit{.body = hit.mBodyID.GetIndexAndSequenceNumber(),
                       .owner = m_impl->physics_system.GetBodyInterface().GetUserData(hit.mBodyID),
                       .normal = {normal.GetX(), normal.GetY(), normal.GetZ()},
                       .distance = hit.mFraction * max_distance};
    }
} // namespace star::physics
