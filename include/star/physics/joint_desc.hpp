#pragma once

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::physics {
    enum class JointKind : u8 {
        Fixed,
        Ball,
        Hinge,
        Slider,
        Spring,
        Rope
    };

    enum class JointMotor : u8 {
        Off,
        Speed,
        Target
    };

    using JointHandle = u32;
    inline constexpr JointHandle NO_JOINT = 0;

    struct JointFrame {
        Vector3 anchor;
        Vector3 axis{0.0f, 1.0f, 0.0f};
        Vector3 side{1.0f, 0.0f, 0.0f};

        [[nodiscard]] bool operator==(const JointFrame&) const = default;
    };

    struct JointDrive {
        JointMotor motor{JointMotor::Off};
        f32 goal{0.0f};
        f32 strength{0.0f};
        f32 friction{0.0f};
        Quaternion turn{0.0f, 0.0f, 0.0f, 1.0f};
        f32 frequency{2.0f};
        f32 stiffness{0.0f};
        f32 damping{0.0f};

        [[nodiscard]] bool operator==(const JointDrive&) const = default;
    };

    struct Spring {
        f32 stiffness{0.0f};
        f32 damping{0.0f};
        f32 most{0.0f};
    };

    struct Hold {
        Vector3 position;
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        Spring along;
        Spring up;
        Spring turn;
    };

    struct JointDesc {
        JointKind kind{JointKind::Fixed};
        JointFrame on_other;
        JointFrame on_body;
        bool has_limits{false};
        f32 lowest{0.0f};
        f32 highest{0.0f};
        f32 swing{0.0f};
        f32 length{0.0f};
        f32 bounce{0.0f};
        f32 damping{0.0f};
        bool collides{false};
        JointDrive drive;

        [[nodiscard]] bool operator==(const JointDesc&) const = default;
    };

    struct JointReading {
        f32 value{0.0f};
        f32 force{0.0f};
    };
} // namespace star::physics
