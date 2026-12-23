#pragma once

#include <algorithm>
#include <map>
#include <mutex>
#include <ranges>
#include <set>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "star/physics/physics_world.hpp"

// clang-format off
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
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
            const bool is_trigger = first.IsSensor() || second.IsSensor();
            if (!is_trigger && (m_characters.contains(first.GetID()) || m_characters.contains(second.GetID())))
                return;
            const RVec3 point = manifold.GetWorldSpaceContactPointOn1(0);
            const Vec3 normal = manifold.mWorldSpaceNormal;
            const std::lock_guard lock{m_mutex};
            m_added.push_back({{first.GetID(), second.GetID()},
                               {.first = first.GetUserData(),
                                .second = second.GetUserData(),
                                .is_trigger = is_trigger,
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

        void add(const Contact& contact) {
            m_events.push_back(contact);
        }

        void know_character(const BodyID& body) {
            m_characters.insert(body);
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

        std::mutex m_mutex;
        std::vector<std::pair<Pair, Contact>> m_added;
        std::vector<Pair> m_removed;
        std::map<Pair, Touch> m_touching;
        std::vector<Contact> m_events;
        std::unordered_set<BodyID> m_characters;
    };

    struct Character {
        Ref<CharacterVirtual> body;
        std::set<u64> touching;
        Vec3 surface{Vec3::sAxisY()};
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
        std::unordered_map<CharacterHandle, Character> characters;
        CharacterHandle next_character{1};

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

    [[nodiscard]] inline Vec3 to_jolt(const math::Vector3& v) {
        return {v.x, v.y, v.z};
    }

    [[nodiscard]] inline math::Vector3 from_jolt(const Vec3& v) {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }
} // namespace star::physics
