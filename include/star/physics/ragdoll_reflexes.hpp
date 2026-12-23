#pragma once

#include <array>
#include <span>
#include <utility>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/physics/physics_world.hpp"

namespace star::components {
    struct Ragdoll;
} // namespace star::components

namespace star::physics {
    struct RagdollPlan;

    struct RagdollBone {
        BodyHandle body{INVALID_BODY};
        JointHandle joint{NO_JOINT};
        math::Placement<f32> before;
        math::Placement<f32> now;
    };

    struct RagdollBody {
        const RagdollPlan& plan;
        std::span<const RagdollBone> bones;
        std::span<const math::Placement<f32>> wanted;
        const components::Ragdoll& settings;
        u64 group{0};
        f32 floor{0.0f};
    };

    class RagdollReflexes {
      public:
        enum class Mood : u8 {
            Standing,
            Falling,
            Lying,
            Rising
        };

        void wake(const RagdollBody& body);
        void act(PhysicsWorld& world, const RagdollBody& body, f32 dt);
        void feel(const RagdollBody& body, const Vector3& point, f32 strength);

        [[nodiscard]] f32 bend_of(u32 part) const;

        [[nodiscard]] Vector3 take_drift() noexcept {
            m_taken = m_taken - m_drift;
            return std::exchange(m_drift, {});
        }

        [[nodiscard]] bool is_troubled() const noexcept {
            return m_mood != Mood::Standing || m_troubled > 0.0f;
        }

        [[nodiscard]] Mood mood() const noexcept {
            return m_mood;
        }

      private:
        struct Limb {
            std::vector<u32> parts;
            f32 upper{0.0f};
            f32 lower{0.0f};
        };

        struct Foot {
            Vector3 place;
            Vector3 from;
            Vector3 to;
            f32 time{1.0f};
        };

        struct Wound {
            u32 part{0};
            Vector3 place;
            f32 time{0.0f};
        };

        struct Senses {
            Vector3 hips;
            Vector3 hips_velocity;
            Vector3 center;
            Vector3 velocity;
            Vector3 up;
            f32 ground{0.0f};
            bool has_ground{false};
        };

        [[nodiscard]] Senses sense(const PhysicsWorld& world, const RagdollBody& body) const;
        void notice_hits(const PhysicsWorld& world, const RagdollBody& body, f32 dt);
        void change_mood(Mood mood);
        void stand(PhysicsWorld& world, const RagdollBody& body, const Senses& senses, f32 dt);
        [[nodiscard]] bool are_feet_moving(const RagdollBody& body, f32 dt);
        void keep_feet(const PhysicsWorld& world, const RagdollBody& body, const Senses& senses, f32 dt);
        void fall(const RagdollBody& body, const Senses& senses);
        void follow_hips(const RagdollBody& body, const Senses& senses);
        void hold_wounds(const RagdollBody& body, f32 dt);
        void hold_up(PhysicsWorld& world, const RagdollBody& body, const Senses& senses, f32 share);
        void let_down(PhysicsWorld& world) const;
        void reach(const RagdollBody& body, const Limb& limb, const Vector3& target, const Vector3& bend);
        void go_limp(PhysicsWorld& world, const RagdollBody& body);
        void flex(PhysicsWorld& world, const RagdollBody& body, f32 strength) const;

        std::vector<Limb> m_legs;
        std::vector<Limb> m_arms;
        std::array<Foot, 2> m_feet;
        std::array<Vector3, 2> m_wanted_feet{};
        bool m_has_feet{false};
        f32 m_since_moved{0.0f};
        std::vector<Quaternion> m_aim;
        std::vector<f32> m_load;
        std::vector<f32> m_effort;
        JointHandle m_hips_hold{NO_JOINT};
        JointHandle m_chest_hold{NO_JOINT};
        std::vector<f32> m_numb;
        std::vector<Vector3> m_speeds;
        std::vector<Wound> m_wounds;
        Vector3 m_drift{};
        Vector3 m_taken{};
        Vector3 m_usual_lean{};
        bool m_is_limp{false};
        Vector3 m_last_wanted{};
        Vector3 m_pace{};
        f32 m_drive{0.0f};
        Mood m_mood{Mood::Standing};
        f32 m_hip_height{1.0f};
        f32 m_since{0.0f};
        f32 m_calm{0.0f};
        f32 m_airborne{0.0f};
        f32 m_troubled{0.0f};
        f32 m_rise_from{0.0f};
        f32 m_risen{1.0f};
        f32 m_ankle{0.0f};
        u32 m_last_step{0};
    };
} // namespace star::physics
