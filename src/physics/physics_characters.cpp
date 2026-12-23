#include "jolt_world.hpp"

namespace star::physics {
    constexpr f32 MOST_OVERLAP = 0.02f;
    constexpr f32 STICK_TO_GROUND = 0.5f;
    constexpr f32 SAME_WAY = 0.98f;

    static RefConst<Shape> capsule_on_feet(const CharacterDesc& desc) {
        const f32 radius = std::max(desc.radius, 0.05f);
        const f32 half = std::max(desc.height * 0.5f - radius, 0.01f);
        return new RotatedTranslatedShape(Vec3(0.0f, half + radius, 0.0f), Quat::sIdentity(),
                                          new CapsuleShape(half, radius));
    }

    static Vec3 surface_under(const CharacterVirtual& character, const BodyInterface& bodies) {
        Vec3 surface = Vec3::sZero();
        for (const auto& contact : character.GetActiveContacts()) {
            if (!contact.mHadCollision || contact.mIsSensorB || character.IsSlopeTooSteep(contact.mContactNormal))
                continue;
            const Vec3 face = bodies.GetTransformedShape(contact.mBodyB)
                                  .GetWorldSpaceSurfaceNormal(contact.mSubShapeIDB, contact.mPosition);
            if (face.Dot(contact.mContactNormal) > SAME_WAY && face.GetY() > surface.GetY())
                surface = face;
        }
        return surface.IsNearZero() ? Vec3::sAxisY() : surface;
    }

    CharacterHandle PhysicsWorld::create_character(const CharacterDesc& desc, const Vector3& position,
                                                   const u64 owner) {
        const auto shape = capsule_on_feet(desc);
        CharacterVirtualSettings settings;
        settings.mShape = shape;
        settings.mInnerBodyShape = shape;
        settings.mInnerBodyLayer = object_layer(desc.layer, true);
        settings.mMaxSlopeAngle = DegreesToRadians(desc.max_slope);
        settings.mMass = desc.mass;
        settings.mMaxStrength = desc.strength;
        settings.mSupportingVolume = Plane(Vec3::sAxisY(), -std::max(desc.radius, 0.05f));
        settings.mEnhancedInternalEdgeRemoval = true;

        const CharacterHandle handle = m_impl->next_character++;
        auto& character = m_impl->characters[handle];
        character.body = new CharacterVirtual(&settings, RVec3(to_jolt(position)), Quat::sIdentity(), owner,
                                              &m_impl->physics_system);
        character.layer = settings.mInnerBodyLayer;
        const auto body = character.body->GetInnerBodyID();
        m_impl->contacts.know_character(body);
        if (const BodyLockWrite lock{m_impl->physics_system.GetBodyLockInterface(), body}; lock.Succeeded())
            lock.GetBody().SetCollisionGroup(group_of(owner));
        return handle;
    }

    void PhysicsWorld::remove_character(const CharacterHandle handle) {
        const auto it = m_impl->characters.find(handle);
        if (it == m_impl->characters.end())
            return;
        m_impl->wake_neighbours(it->second.body->GetInnerBodyID());
        m_impl->contacts.forget_character(it->second.body->GetInnerBodyID());
        m_impl->characters.erase(it);
    }

    bool PhysicsWorld::reshape_character(const CharacterHandle handle, const CharacterDesc& desc) {
        auto& body = *m_impl->characters.at(handle).body;
        auto& system = m_impl->physics_system;
        const auto shape = capsule_on_feet(desc);
        const ObjectLayer layer = object_layer(desc.layer, true);
        if (!body.SetShape(shape, MOST_OVERLAP, system.GetDefaultBroadPhaseLayerFilter(layer),
                           system.GetDefaultLayerFilter(layer), OtherGroups{body.GetUserData()}, {},
                           m_impl->temp_allocator))
            return false;
        body.SetInnerBodyShape(shape);
        system.GetBodyInterface().SetObjectLayer(body.GetInnerBodyID(), layer);
        m_impl->characters.at(handle).layer = layer;
        body.SetMaxSlopeAngle(DegreesToRadians(desc.max_slope));
        body.SetMass(desc.mass);
        body.SetMaxStrength(desc.strength);
        return true;
    }

    void PhysicsWorld::place_character(const CharacterHandle handle, const Vector3& position) {
        const auto& character = m_impl->characters.at(handle);
        auto& body = *character.body;
        const auto& system = m_impl->physics_system;
        body.SetPosition(RVec3(to_jolt(position)));
        body.RefreshContacts(system.GetDefaultBroadPhaseLayerFilter(character.layer),
                             system.GetDefaultLayerFilter(character.layer), OtherGroups{body.GetUserData()}, {},
                             m_impl->temp_allocator);
    }

    CharacterPlace PhysicsWorld::character_place(const CharacterHandle handle) const {
        const auto& character = m_impl->characters.at(handle);
        auto& body = *character.body;
        body.UpdateGroundVelocity();
        return {
            .position = from_jolt(Vec3(body.GetPosition())),
            .ground_normal = from_jolt(character.surface),
            .ground_velocity = from_jolt(body.GetGroundVelocity()),
            .ground = body.GetGroundUserData(),
            .is_on_ground = body.GetGroundState() == CharacterBase::EGroundState::OnGround,
        };
    }

    CharacterPlace PhysicsWorld::move_character(const CharacterHandle handle, const CharacterStep& step) {
        auto& character = m_impl->characters.at(handle);
        auto& body = *character.body;
        const auto& system = m_impl->physics_system;

        body.SetLinearVelocity(body.CancelVelocityTowardsSteepSlopes(to_jolt(step.velocity)));
        CharacterVirtual::ExtendedUpdateSettings settings;
        settings.mWalkStairsStepUp = Vec3(0.0f, step.step_height, 0.0f);
        settings.mStickToFloorStepDown = Vec3(0.0f, -std::max(step.step_height, STICK_TO_GROUND), 0.0f);
        body.ExtendedUpdate(
            step.dt, to_jolt(step.gravity), settings, system.GetDefaultBroadPhaseLayerFilter(character.layer),
            system.GetDefaultLayerFilter(character.layer), OtherGroups{body.GetUserData()}, {}, m_impl->temp_allocator);

        std::set<u64> touching;
        for (const auto& contact : body.GetActiveContacts()) {
            if (!contact.mHadCollision || contact.mIsSensorB)
                continue;
            touching.insert(contact.mUserData);
            const f32 speed = (contact.mLinearVelocity - to_jolt(step.velocity)).Dot(contact.mContactNormal);
            if (!character.touching.contains(contact.mUserData))
                m_impl->contacts.add({.first = body.GetUserData(),
                                      .second = contact.mUserData,
                                      .point = from_jolt(Vec3(contact.mPosition)),
                                      .normal = from_jolt(-contact.mContactNormal),
                                      .speed = std::max(speed, 0.0f)});
        }
        for (const u64 left : character.touching)
            if (!touching.contains(left))
                m_impl->contacts.add({.first = body.GetUserData(), .second = left, .has_begun = false});
        character.touching = std::move(touching);
        character.surface = surface_under(body, system.GetBodyInterface());
        return character_place(handle);
    }
} // namespace star::physics
