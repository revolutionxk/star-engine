#include <algorithm>
#include <cmath>

#include "jolt_world.hpp"

namespace star::physics {
    constexpr f32 MOTOR_DAMPING = 1.0f;

    static BodyID body_id(const BodyHandle handle) {
        return handle == INVALID_BODY ? BodyID() : BodyID(handle);
    }

    static JointFrame from_center(const BodyInterface& bodies, const BodyID& body, JointFrame frame) {
        if (!body.IsInvalid())
            frame.anchor = frame.anchor - from_jolt(bodies.GetShape(body)->GetCenterOfMass());
        return frame;
    }

    static MotorSettings motor_of(const JointDrive& drive) {
        if (drive.stiffness > 0.0f) {
            MotorSettings motor;
            motor.mSpringSettings = {ESpringMode::StiffnessAndDamping, drive.stiffness, drive.damping};
            motor.SetForceLimit(drive.strength);
            motor.SetTorqueLimit(drive.strength);
            return motor;
        }
        return {drive.frequency, MOTOR_DAMPING, drive.strength, drive.strength};
    }

    static Ref<TwoBodyConstraintSettings> fixed(const JointFrame& a, const JointFrame& b) {
        Ref settings = new FixedConstraintSettings;
        settings->mSpace = EConstraintSpace::LocalToBodyCOM;
        settings->mPoint1 = RVec3(to_jolt(a.anchor));
        settings->mAxisX1 = to_jolt(a.side);
        settings->mAxisY1 = to_jolt(a.axis);
        settings->mPoint2 = RVec3(to_jolt(b.anchor));
        settings->mAxisX2 = to_jolt(b.side);
        settings->mAxisY2 = to_jolt(b.axis);
        return settings.GetPtr();
    }

    static Ref<TwoBodyConstraintSettings> ball(const JointDesc& desc, const JointFrame& a, const JointFrame& b) {
        if (!desc.has_limits) {
            Ref settings = new PointConstraintSettings;
            settings->mSpace = EConstraintSpace::LocalToBodyCOM;
            settings->mPoint1 = RVec3(to_jolt(a.anchor));
            settings->mPoint2 = RVec3(to_jolt(b.anchor));
            return settings.GetPtr();
        }
        Ref settings = new SwingTwistConstraintSettings;
        settings->mSpace = EConstraintSpace::LocalToBodyCOM;
        settings->mPosition1 = RVec3(to_jolt(a.anchor));
        settings->mTwistAxis1 = to_jolt(a.axis);
        settings->mPlaneAxis1 = to_jolt(a.side);
        settings->mPosition2 = RVec3(to_jolt(b.anchor));
        settings->mTwistAxis2 = to_jolt(b.axis);
        settings->mPlaneAxis2 = to_jolt(b.side);
        settings->mNormalHalfConeAngle = settings->mPlaneHalfConeAngle = std::clamp(desc.swing, 0.0f, JPH_PI);
        settings->mTwistMinAngle = std::clamp(desc.lowest, -JPH_PI, 0.0f);
        settings->mTwistMaxAngle = std::clamp(desc.highest, 0.0f, JPH_PI);
        settings->mMaxFrictionTorque = desc.drive.friction;
        return settings.GetPtr();
    }

    static Ref<TwoBodyConstraintSettings> hinge(const JointDesc& desc, const JointFrame& a, const JointFrame& b) {
        Ref settings = new HingeConstraintSettings;
        settings->mSpace = EConstraintSpace::LocalToBodyCOM;
        settings->mPoint1 = RVec3(to_jolt(a.anchor));
        settings->mHingeAxis1 = to_jolt(a.axis);
        settings->mNormalAxis1 = to_jolt(a.side);
        settings->mPoint2 = RVec3(to_jolt(b.anchor));
        settings->mHingeAxis2 = to_jolt(b.axis);
        settings->mNormalAxis2 = to_jolt(b.side);
        if (desc.has_limits) {
            settings->mLimitsMin = std::clamp(desc.lowest, -JPH_PI, 0.0f);
            settings->mLimitsMax = std::clamp(desc.highest, 0.0f, JPH_PI);
        }
        settings->mMaxFrictionTorque = desc.drive.friction;
        settings->mMotorSettings = motor_of(desc.drive);
        return settings.GetPtr();
    }

    static Ref<TwoBodyConstraintSettings> slider(const JointDesc& desc, const JointFrame& a, const JointFrame& b) {
        Ref settings = new SliderConstraintSettings;
        settings->mSpace = EConstraintSpace::LocalToBodyCOM;
        settings->mPoint1 = RVec3(to_jolt(a.anchor));
        settings->mSliderAxis1 = to_jolt(a.axis);
        settings->mNormalAxis1 = to_jolt(a.side);
        settings->mPoint2 = RVec3(to_jolt(b.anchor));
        settings->mSliderAxis2 = to_jolt(b.axis);
        settings->mNormalAxis2 = to_jolt(b.side);
        if (desc.has_limits) {
            settings->mLimitsMin = std::min(desc.lowest, 0.0f);
            settings->mLimitsMax = std::max(desc.highest, 0.0f);
        }
        settings->mMaxFrictionForce = desc.drive.friction;
        settings->mMotorSettings = motor_of(desc.drive);
        return settings.GetPtr();
    }

    static Ref<TwoBodyConstraintSettings> distance(const JointDesc& desc, const JointFrame& a, const JointFrame& b) {
        Ref settings = new DistanceConstraintSettings;
        settings->mSpace = EConstraintSpace::LocalToBodyCOM;
        settings->mPoint1 = RVec3(to_jolt(a.anchor));
        settings->mPoint2 = RVec3(to_jolt(b.anchor));
        settings->mMaxDistance = std::max(desc.length, 0.0f);
        settings->mMinDistance = desc.kind == JointKind::Rope ? 0.0f : settings->mMaxDistance;
        if (desc.kind == JointKind::Spring)
            settings->mLimitsSpringSettings = {ESpringMode::FrequencyAndDamping, desc.bounce, desc.damping};
        return settings.GetPtr();
    }

    static Ref<TwoBodyConstraintSettings> settings_of(const JointDesc& desc, const JointFrame& a, const JointFrame& b) {
        switch (desc.kind) {
            case JointKind::Fixed:
                return fixed(a, b);
            case JointKind::Ball:
                return ball(desc, a, b);
            case JointKind::Hinge:
                return hinge(desc, a, b);
            case JointKind::Slider:
                return slider(desc, a, b);
            case JointKind::Spring:
            case JointKind::Rope:
                return distance(desc, a, b);
        }
        return fixed(a, b);
    }

    static EMotorState motor_state(const JointMotor motor) {
        switch (motor) {
            case JointMotor::Off:
                return EMotorState::Off;
            case JointMotor::Speed:
                return EMotorState::Velocity;
            case JointMotor::Target:
                return EMotorState::Position;
        }
        return EMotorState::Off;
    }

    JointHandle PhysicsWorld::create_joint(const JointDesc& desc, const BodyHandle other, const BodyHandle body) {
        auto& bodies = m_impl->physics_system.GetBodyInterface();
        const auto a = body_id(other);
        const auto b = body_id(body);
        const auto settings =
            settings_of(desc, from_center(bodies, a, desc.on_other), from_center(bodies, b, desc.on_body));
        Ref constraint = bodies.CreateConstraint(settings, a, b);
        if (!constraint)
            return NO_JOINT;
        m_impl->physics_system.AddConstraint(constraint);
        const JointHandle handle = m_impl->next_joint++;
        m_impl->joints[handle] = {constraint, desc.kind, a, b, desc.collides};
        if (!desc.collides)
            m_impl->contacts.let_through(a, b);
        drive_joint(handle, desc.drive);
        return handle;
    }

    void PhysicsWorld::remove_joint(const JointHandle handle) {
        const auto found = m_impl->joints.find(handle);
        if (found == m_impl->joints.end())
            return;
        m_impl->drop(found->second);
        m_impl->joints.erase(found);
    }

    void PhysicsWorld::drive_joint(const JointHandle handle, const JointDrive& drive) {
        const auto found = m_impl->joints.find(handle);
        if (found == m_impl->joints.end())
            return;
        const auto& joint = found->second;
        if (joint.kind == JointKind::Hinge) {
            auto& hinge = static_cast<HingeConstraint&>(*joint.constraint);
            hinge.GetMotorSettings() = motor_of(drive);
            hinge.SetMaxFrictionTorque(drive.friction);
            hinge.SetMotorState(motor_state(drive.motor));
            hinge.SetTargetAngularVelocity(drive.goal);
            hinge.SetTargetAngle(drive.goal);
        } else if (joint.kind == JointKind::Slider) {
            auto& slider = static_cast<SliderConstraint&>(*joint.constraint);
            slider.GetMotorSettings() = motor_of(drive);
            slider.SetMaxFrictionForce(drive.friction);
            slider.SetMotorState(motor_state(drive.motor));
            slider.SetTargetVelocity(drive.goal);
            slider.SetTargetPosition(drive.goal);
        } else if (joint.kind == JointKind::Ball && joint.constraint->GetSubType() == EConstraintSubType::SwingTwist) {
            auto& ball = static_cast<SwingTwistConstraint&>(*joint.constraint);
            const auto state = drive.motor == JointMotor::Target ? EMotorState::Position : EMotorState::Off;
            ball.GetSwingMotorSettings() = ball.GetTwistMotorSettings() = motor_of(drive);
            ball.SetMaxFrictionTorque(drive.friction);
            ball.SetSwingMotorState(state);
            ball.SetTwistMotorState(state);
            ball.SetTargetOrientationBS(to_jolt(drive.turn));
        }
        m_impl->physics_system.GetBodyInterface().ActivateConstraint(joint.constraint);
    }

    JointHandle PhysicsWorld::hold_body(const BodyHandle body) {
        if (body == INVALID_BODY)
            return NO_JOINT;
        SixDOFConstraintSettings settings;
        settings.mSpace = EConstraintSpace::LocalToBodyCOM;
        const BodyID id(body);
        auto& bodies = m_impl->physics_system.GetBodyInterface();
        settings.mPosition2 = RVec3(-bodies.GetShape(id)->GetCenterOfMass());
        for (int axis = 0; axis < SixDOFConstraintSettings::EAxis::Num; ++axis)
            settings.MakeFreeAxis(static_cast<SixDOFConstraintSettings::EAxis>(axis));
        Ref constraint = bodies.CreateConstraint(&settings, BodyID(), id);
        if (!constraint)
            return NO_JOINT;
        m_impl->physics_system.AddConstraint(constraint);
        const JointHandle handle = m_impl->next_joint++;
        m_impl->joints[handle] = {constraint, JointKind::Fixed, BodyID(), id, true};
        return handle;
    }

    void PhysicsWorld::drive_hold(const JointHandle handle, const Hold& hold) {
        using Axis = SixDOFConstraintSettings::EAxis;
        const auto found = m_impl->joints.find(handle);
        if (found == m_impl->joints.end() || found->second.constraint->GetSubType() != EConstraintSubType::SixDOF)
            return;
        auto& constraint = static_cast<SixDOFConstraint&>(*found->second.constraint);
        const auto drive = [&constraint](const Axis axis, const Spring& spring) {
            auto& motor = constraint.GetMotorSettings(axis);
            motor.mSpringSettings = {ESpringMode::StiffnessAndDamping, spring.stiffness, spring.damping};
            motor.SetForceLimit(spring.most);
            motor.SetTorqueLimit(spring.most);
            constraint.SetMotorState(axis, spring.most > 0.0f ? EMotorState::Position : EMotorState::Off);
        };
        drive(Axis::TranslationX, hold.along);
        drive(Axis::TranslationY, hold.up);
        drive(Axis::TranslationZ, hold.along);
        for (const auto axis : {Axis::RotationX, Axis::RotationY, Axis::RotationZ})
            drive(axis, hold.turn);
        constraint.SetTargetPositionCS(to_jolt(hold.position));
        constraint.SetTargetOrientationCS(to_jolt(hold.rotation));
        m_impl->physics_system.GetBodyInterface().ActivateConstraint(&constraint);
    }

    JointReading PhysicsWorld::read_joint(const JointHandle handle, const f32 dt) const {
        const auto found = m_impl->joints.find(handle);
        if (found == m_impl->joints.end() || dt <= 0.0f)
            return {};
        const auto& [constraint, kind, a, b, collides] = found->second;
        const auto pull = [dt](const Vec3 lambda) { return lambda.Length() / dt; };
        switch (kind) {
            case JointKind::Fixed:
                if (constraint->GetSubType() != EConstraintSubType::Fixed)
                    return {};
                return {0.0f, pull(static_cast<const FixedConstraint&>(*constraint).GetTotalLambdaPosition())};
            case JointKind::Ball:
                return {0.0f,
                        constraint->GetSubType() == EConstraintSubType::Point
                            ? pull(static_cast<const PointConstraint&>(*constraint).GetTotalLambdaPosition())
                            : pull(static_cast<const SwingTwistConstraint&>(*constraint).GetTotalLambdaPosition())};
            case JointKind::Hinge: {
                const auto& hinge = static_cast<const HingeConstraint&>(*constraint);
                return {hinge.GetCurrentAngle(), pull(hinge.GetTotalLambdaPosition())};
            }
            case JointKind::Slider: {
                const auto& slider = static_cast<const SliderConstraint&>(*constraint);
                const auto across = slider.GetTotalLambdaPosition();
                return {slider.GetCurrentPosition(),
                        pull(Vec3(across[0], across[1], slider.GetTotalLambdaPositionLimits()))};
            }
            case JointKind::Spring:
            case JointKind::Rope: {
                const auto& bodies = m_impl->physics_system.GetBodyInterface();
                const auto& line = static_cast<const DistanceConstraint&>(*constraint);
                const auto place = [&](const BodyID& body, const Mat44& local) {
                    const Vec3 anchor = local.GetTranslation();
                    return body.IsInvalid() ? anchor : Vec3(bodies.GetCenterOfMassTransform(body) * anchor);
                };
                const Vec3 between =
                    place(a, line.GetConstraintToBody1Matrix()) - place(b, line.GetConstraintToBody2Matrix());
                return {between.Length(), std::abs(line.GetTotalLambdaPosition()) / dt};
            }
        }
        return {};
    }
} // namespace star::physics
