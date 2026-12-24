#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <ranges>
#include <set>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "collision_shapes.hpp"
#include "star/physics/physics_world.hpp"

// clang-format off
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/RegisterTypes.h>
// clang-format on

using namespace JPH;

namespace star::physics {
    [[nodiscard]] constexpr ObjectLayer object_layer(const u8 layer, const bool is_moving) {
        return static_cast<ObjectLayer>(layer * 2 + (is_moving ? 1 : 0));
    }

    [[nodiscard]] constexpr bool is_moving(const ObjectLayer layer) {
        return (layer & 1) != 0;
    }

    [[nodiscard]] constexpr std::size_t collision_layer(const ObjectLayer layer) {
        return layer / 2;
    }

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
            return is_moving(layer) ? broad_phase_layers::MOVING : broad_phase_layers::NON_MOVING;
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
            return is_moving(object) || broad_phase == broad_phase_layers::MOVING;
        }
    };

    class CollidingLayers final : public ObjectLayerPairFilter {
      public:
        void use(const CollisionLayers& layers) {
            m_layers = layers;
        }

        bool ShouldCollide(const ObjectLayer a, const ObjectLayer b) const override {
            return (is_moving(a) || is_moving(b)) && m_layers.are_colliding(collision_layer(a), collision_layer(b));
        }

      private:
        CollisionLayers m_layers;
    };

    class LayersInMask final : public ObjectLayerFilter {
      public:
        explicit LayersInMask(const LayerMask mask) : m_mask(mask) {}

        bool ShouldCollide(const ObjectLayer layer) const override {
            return (m_mask >> collision_layer(layer) & 1) != 0;
        }

      private:
        LayerMask m_mask;
    };

    [[nodiscard]] inline CollisionGroup group_of(const u64 entity) {
        const auto id = static_cast<CollisionGroup::GroupID>(entity);
        return {nullptr, entity != 0 ? id : CollisionGroup::cInvalidGroup, CollisionGroup::cInvalidSubGroup};
    }

    [[nodiscard]] inline bool is_same_group(const CollisionGroup& a, const CollisionGroup& b) {
        return a.GetGroupID() != CollisionGroup::cInvalidGroup && a.GetGroupID() == b.GetGroupID();
    }

    class OtherGroups : public BodyFilter {
      public:
        explicit OtherGroups(const u64 group) : m_group(group_of(group)) {}

        bool ShouldCollideLocked(const Body& body) const override {
            return !is_same_group(m_group, body.GetCollisionGroup());
        }

      private:
        CollisionGroup m_group;
    };

    class SolidOtherGroups final : public OtherGroups {
      public:
        using OtherGroups::OtherGroups;

        bool ShouldCollideLocked(const Body& body) const override {
            return !body.IsSensor() && OtherGroups::ShouldCollideLocked(body);
        }
    };

    struct Surface {
        f32 friction{0.0f};
        f32 restitution{0.0f};
    };

    class Surfaces {
      public:
        void keep(const BodyID& body, std::vector<Surface> of_parts) {
            m_parts[body] = std::move(of_parts);
        }

        void forget(const BodyID& body) {
            m_parts.erase(body);
        }

        void mix(const Body& first, const Body& second, const ContactManifold& manifold,
                 ContactSettings& settings) const {
            const auto a = at(first, manifold.mSubShapeID1);
            const auto b = at(second, manifold.mSubShapeID2);
            settings.mCombinedFriction = std::sqrt(a.friction * b.friction);
            settings.mCombinedRestitution = std::max(a.restitution, b.restitution);
        }

      private:
        [[nodiscard]] Surface at(const Body& body, const SubShapeID& part) const {
            const auto known = m_parts.find(body.GetID());
            if (known == m_parts.end() || body.GetShape()->GetSubType() != EShapeSubType::StaticCompound)
                return {body.GetFriction(), body.GetRestitution()};
            SubShapeID rest;
            return known
                ->second[static_cast<const StaticCompoundShape*>(body.GetShape())->GetSubShapeIndexFromID(part, rest)];
        }

        std::unordered_map<BodyID, std::vector<Surface>> m_parts;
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
        explicit ContactLog(const Surfaces& surfaces) : m_surfaces(surfaces) {}

        ValidateResult OnContactValidate(const Body& first, const Body& second, RVec3Arg,
                                         const CollideShapeResult&) override {
            return is_same_group(first.GetCollisionGroup(), second.GetCollisionGroup()) ||
                           m_joined.contains(std::minmax(first.GetID(), second.GetID()))
                       ? ValidateResult::RejectAllContactsForThisBodyPair
                       : ValidateResult::AcceptAllContactsForThisBodyPair;
        }

        void OnContactPersisted(const Body& first, const Body& second, const ContactManifold& manifold,
                                ContactSettings& settings) override {
            m_surfaces.mix(first, second, manifold, settings);
        }

        void OnContactAdded(const Body& first, const Body& second, const ContactManifold& manifold,
                            ContactSettings& settings) override {
            m_surfaces.mix(first, second, manifold, settings);
            const bool is_trigger = first.IsSensor() || second.IsSensor();
            if (!is_trigger && (m_characters.contains(first.GetID()) || m_characters.contains(second.GetID())))
                return;
            const RVec3 point = manifold.GetWorldSpaceContactPointOn1(0);
            const Vec3 normal = manifold.mWorldSpaceNormal;
            const f32 speed = (first.GetPointVelocity(point) - second.GetPointVelocity(point)).Dot(normal);
            const std::lock_guard lock{m_mutex};
            m_added.push_back({{first.GetID(), second.GetID()},
                               {.first = first.GetUserData(),
                                .second = second.GetUserData(),
                                .is_trigger = is_trigger,
                                .point = {static_cast<f32>(point.GetX()), static_cast<f32>(point.GetY()),
                                          static_cast<f32>(point.GetZ())},
                                .normal = {normal.GetX(), normal.GetY(), normal.GetZ()},
                                .speed = std::max(speed, 0.0f)}});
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

        void add(const Contact& contact) {
            m_events.push_back(contact);
        }

        void let_through(const BodyID& a, const BodyID& b) {
            m_joined.insert(std::minmax(a, b));
        }

        void stop_letting_through(const BodyID& a, const BodyID& b) {
            if (const auto found = m_joined.find(std::minmax(a, b)); found != m_joined.end())
                m_joined.erase(found);
        }

        void know_character(const BodyID& body) {
            m_characters.insert(body);
        }

        [[nodiscard]] bool is_character(const BodyID& body) const {
            return m_characters.contains(body);
        }

        void forget_character(const BodyID& body) {
            m_characters.erase(body);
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

        const Surfaces& m_surfaces;
        std::mutex m_mutex;
        std::vector<std::pair<Pair, Contact>> m_added;
        std::vector<Pair> m_removed;
        std::map<Pair, Touch> m_touching;
        std::vector<Contact> m_events;
        std::unordered_set<BodyID> m_characters;
        std::multiset<Pair> m_joined;
    };

    struct Character {
        Ref<CharacterVirtual> body;
        ObjectLayer layer{object_layer(DEFAULT_LAYER, true)};
        std::set<u64> touching;
        Vec3 surface{Vec3::sAxisY()};
    };

    struct JoinedBodies {
        Ref<TwoBodyConstraint> constraint;
        JointKind kind{JointKind::Fixed};
        BodyID other;
        BodyID body;
        bool collides{false};
    };

    struct PhysicsWorld::Impl {
        JoltInitGuard jolt_guard;

        BroadPhaseMapping broad_phase_mapping;
        ObjectVsBroadPhaseFilter object_vs_broad_phase_filter;
        CollidingLayers colliding_layers;

        TempAllocatorImpl temp_allocator{32 * 1024 * 1024};
        JobSystemThreadPool job_system{cMaxPhysicsJobs, cMaxPhysicsBarriers,
                                       std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 1)};
        PhysicsSystem physics_system;
        Surfaces surfaces;
        ContactLog contacts{surfaces};
        CollisionShapes shapes;
        std::unordered_map<CharacterHandle, Character> characters;
        CharacterHandle next_character{1};
        std::unordered_map<JointHandle, JoinedBodies> joints;
        JointHandle next_joint{1};
        std::unordered_map<VehicleHandle, Ref<VehicleConstraint>> vehicles;
        VehicleHandle next_vehicle{1};

        explicit Impl(const math::Vector3& gravity) {
            constexpr uint max_bodies = 65536;
            constexpr uint num_body_mutexes = 0;
            constexpr uint max_body_pairs = 65536;
            constexpr uint max_contact_constraints = 10240;

            physics_system.Init(max_bodies, num_body_mutexes, max_body_pairs, max_contact_constraints,
                                broad_phase_mapping, object_vs_broad_phase_filter, colliding_layers);
            physics_system.SetGravity(Vec3(gravity.x, gravity.y, gravity.z));
            physics_system.SetContactListener(&contacts);
        }

        void drop(const JoinedBodies& joint) {
            physics_system.GetBodyInterface().ActivateConstraint(joint.constraint);
            physics_system.RemoveConstraint(joint.constraint);
            if (!joint.collides)
                contacts.stop_letting_through(joint.other, joint.body);
        }

        void drop(const Ref<VehicleConstraint>& vehicle) {
            physics_system.RemoveStepListener(vehicle);
            physics_system.RemoveConstraint(vehicle);
        }

        void drop_vehicles_of(const BodyID& body) {
            std::erase_if(vehicles, [&](const auto& entry) {
                const bool is_on_it = entry.second->GetVehicleBody()->GetID() == body;
                if (is_on_it)
                    drop(entry.second);
                return is_on_it;
            });
        }

        void drop_joints_of(const BodyID& body) {
            std::erase_if(joints, [&](const auto& entry) {
                const auto& joint = entry.second;
                if (joint.other != body && joint.body != body)
                    return false;
                drop(joint);
                return true;
            });
        }

        void wake_neighbours(const BodyID& id) {
            constexpr f32 contact_margin = 0.05f;
            BodyInterface& bodies = physics_system.GetBodyInterface();
            AABox bounds = bodies.GetTransformedShape(id).GetWorldSpaceBounds();
            bounds.ExpandBy(Vec3::sReplicate(contact_margin));
            bodies.ActivateBodiesInAABox(bounds, {}, {});
        }
    };
} // namespace star::physics
