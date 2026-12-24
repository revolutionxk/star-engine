#include <algorithm>
#include <cmath>

#include "jolt_world.hpp"

namespace star::physics {
    constexpr f32 SAME_AXLE = 0.3f;
    constexpr f32 GRAVITY = 9.81f;
    constexpr f32 MOST_SAG = 0.5f;
    constexpr f32 IDLE_RPM = 1000.0f;
    constexpr f32 SHIFTS_UP_AT = 0.72f;
    constexpr f32 SHIFTS_DOWN_AT = 0.36f;
    constexpr f32 TIRE_WEIGHT = 200.0f;

    struct Axle {
        int left{-1};
        int right{-1};
    };

    static std::vector<Axle> axles_of(const VehicleDesc& desc, const auto& is_wanted) {
        std::vector<Axle> axles;
        std::vector<bool> is_taken(desc.wheels.size());
        for (std::size_t i = 0; i < desc.wheels.size(); ++i) {
            if (is_taken[i] || !is_wanted(desc.wheels[i]))
                continue;
            is_taken[i] = true;
            Axle axle;
            const auto side = [&](const std::size_t wheel) -> int& {
                return desc.wheels[wheel].place.x < 0.0f ? axle.left : axle.right;
            };
            side(i) = static_cast<int>(i);
            for (std::size_t other = i + 1; other < desc.wheels.size(); ++other) {
                const auto& a = desc.wheels[i].place;
                const auto& b = desc.wheels[other].place;
                if (is_taken[other] || !is_wanted(desc.wheels[other]) || std::abs(a.z - b.z) > SAME_AXLE ||
                    a.x * b.x >= 0.0f)
                    continue;
                side(other) = static_cast<int>(other);
                is_taken[other] = true;
                break;
            }
            axles.push_back(axle);
        }
        return axles;
    }

    static Ref<WheelSettingsWV> wheel_of(const WheelDesc& desc, const VehicleDesc& vehicle) {
        const f32 travel = std::max(desc.travel, 0.01f);
        const f32 swing = radians(360.0f) * std::max(desc.stiffness, 0.1f);
        const f32 sag = std::min(GRAVITY / (swing * swing), travel * MOST_SAG);
        Ref wheel = new WheelSettingsWV;
        wheel->mPosition = to_jolt(desc.place + Vector3{0.0f, travel - sag, 0.0f});
        wheel->mWheelForward = Vec3(0.0f, 0.0f, -1.0f);
        wheel->mSuspensionMinLength = 0.0f;
        wheel->mSuspensionMaxLength = travel;
        wheel->mSuspensionSpring = {ESpringMode::FrequencyAndDamping, desc.stiffness, desc.damping};
        wheel->mRadius = std::max(desc.radius, 0.01f);
        wheel->mWidth = std::max(desc.width, 0.01f);
        wheel->mInertia = 0.5f * TIRE_WEIGHT * desc.width * desc.radius * desc.radius;
        wheel->mMaxSteerAngle = desc.steers;
        wheel->mMaxBrakeTorque = vehicle.brakes;
        wheel->mMaxHandBrakeTorque = desc.has_hand_brake ? vehicle.hand_brake : 0.0f;
        for (auto* friction : {&wheel->mLongitudinalFriction, &wheel->mLateralFriction})
            for (auto& point : friction->mPoints)
                point.mY *= desc.grip;
        return wheel;
    }

    VehicleHandle PhysicsWorld::create_vehicle(const VehicleDesc& desc, const BodyHandle body) {
        const BodyID id(body);
        const BodyLockWrite lock{m_impl->physics_system.GetBodyLockInterface(), id};
        if (!lock.Succeeded() || !lock.GetBody().IsDynamic())
            return NO_VEHICLE;

        VehicleConstraintSettings settings;
        settings.mForward = Vec3(0.0f, 0.0f, -1.0f);
        settings.mMaxPitchRollAngle = std::clamp(desc.most_lean, 0.0f, JPH_PI);
        for (const auto& wheel : desc.wheels)
            settings.mWheels.push_back(wheel_of(wheel, desc).GetPtr());

        Ref controller = new WheeledVehicleControllerSettings;
        controller->mEngine.mMaxTorque = desc.torque;
        controller->mEngine.mMaxRPM = std::max(desc.top_rpm, IDLE_RPM * 1.5f);
        controller->mEngine.mMinRPM = IDLE_RPM;
        controller->mTransmission.mShiftUpRPM = controller->mEngine.mMaxRPM * SHIFTS_UP_AT;
        controller->mTransmission.mShiftDownRPM = controller->mEngine.mMaxRPM * SHIFTS_DOWN_AT;
        const auto driven = axles_of(desc, [](const WheelDesc& wheel) { return wheel.drives; });
        for (const auto& [left, right] : driven) {
            VehicleDifferentialSettings differential;
            differential.mLeftWheel = left;
            differential.mRightWheel = right;
            differential.mLeftRightSplit = left < 0 ? 1.0f : right < 0 ? 0.0f : 0.5f;
            differential.mEngineTorqueRatio = 1.0f / static_cast<f32>(driven.size());
            controller->mDifferentials.push_back(differential);
        }
        settings.mController = controller;
        for (const auto& [left, right] : axles_of(desc, [](const WheelDesc&) { return true; })) {
            if (left < 0 || right < 0 || desc.sway_bar <= 0.0f)
                continue;
            VehicleAntiRollBar bar;
            bar.mLeftWheel = left;
            bar.mRightWheel = right;
            bar.mStiffness = desc.sway_bar;
            settings.mAntiRollBars.push_back(bar);
        }

        Ref constraint = new VehicleConstraint(lock.GetBody(), settings);
        constraint->SetVehicleCollisionTester(new VehicleCollisionTesterCastCylinder(lock.GetBody().GetObjectLayer()));
        m_impl->physics_system.AddConstraint(constraint);
        m_impl->physics_system.AddStepListener(constraint);
        const auto handle = m_impl->next_vehicle++;
        m_impl->vehicles.emplace(handle, constraint);
        return handle;
    }

    void PhysicsWorld::remove_vehicle(const VehicleHandle handle) const {
        const auto found = m_impl->vehicles.find(handle);
        if (found == m_impl->vehicles.end())
            return;
        m_impl->drop(found->second);
        m_impl->vehicles.erase(found);
    }

    void PhysicsWorld::drive_vehicle(const VehicleHandle handle, const VehicleInput& input) const {
        const auto found = m_impl->vehicles.find(handle);
        if (found == m_impl->vehicles.end())
            return;
        auto* controller = static_cast<WheeledVehicleController*>(found->second->GetController());
        controller->SetDriverInput(input.throttle, input.steer, input.brake, input.hand_brake);
        if (input.throttle != 0.0f || input.steer != 0.0f)
            m_impl->physics_system.GetBodyInterface().ActivateBody(found->second->GetVehicleBody()->GetID());
    }

    VehicleReading PhysicsWorld::read_vehicle(const VehicleHandle handle) const {
        const auto found = m_impl->vehicles.find(handle);
        if (found == m_impl->vehicles.end())
            return {};
        const auto& vehicle = *found->second;
        const auto& controller = *static_cast<const WheeledVehicleController*>(vehicle.GetController());
        const auto& body = *vehicle.GetVehicleBody();
        VehicleReading reading{
            .speed = body.GetLinearVelocity().Dot(body.GetRotation() * vehicle.GetLocalForward()),
            .rpm = controller.GetEngine().GetCurrentRPM(),
            .gear = controller.GetTransmission().GetCurrentGear(),
        };
        for (uint i = 0; i < vehicle.GetWheels().size(); ++i) {
            const auto place = vehicle.GetWheelLocalTransform(i, Vec3::sAxisX(), Vec3::sAxisY());
            const auto& wheel = *static_cast<const WheelWV*>(vehicle.GetWheel(i));
            const auto turn = place.GetQuaternion().Normalized();
            reading.wheels.push_back(
                {.position = from_jolt(place.GetTranslation()),
                 .rotation = {turn.GetX(), turn.GetY(), turn.GetZ(), turn.GetW()},
                 .slip = wheel.HasContact() ? std::max(std::abs(wheel.mLongitudinalSlip), std::abs(wheel.mLateralSlip))
                                            : 0.0f,
                 .is_on_ground = wheel.HasContact()});
        }
        return reading;
    }
} // namespace star::physics
