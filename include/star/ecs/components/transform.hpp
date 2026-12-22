#pragma once
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Transform {
        Vector3 position{0.0f, 0.0f, 0.0f};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        Vector3 scale{1.0f, 1.0f, 1.0f};

        [[nodiscard]] Matrix4 to_matrix() const {
            return Matrix4::translate(position) * Matrix4::from_quaternion(rotation) * Matrix4::scale(scale);
        }

        [[nodiscard]] static Transform from_matrix(const Matrix4& matrix) {
            const auto& m = matrix.m;
            const Vector3 x{m[0], m[1], m[2]};
            const Vector3 y{m[4], m[5], m[6]};
            const Vector3 z{m[8], m[9], m[10]};
            const bool mirrored = x.cross(y).dot(z) < 0.0f;

            Transform result;
            result.position = {m[12], m[13], m[14]};
            result.scale = {mirrored ? -x.length() : x.length(), y.length(), z.length()};

            Matrix4 rotation = Matrix4::identity();
            const f32 lengths[]{result.scale.x, result.scale.y, result.scale.z};
            for (u32 axis = 0; axis < 3; ++axis) {
                if (std::abs(lengths[axis]) <= 1e-6f)
                    continue;
                for (u32 row = 0; row < 3; ++row)
                    rotation.m[axis * 4 + row] = m[axis * 4 + row] / lengths[axis];
            }
            result.rotation = rotation.to_quaternion();
            return result;
        }

        [[nodiscard]] Vector3 forward() const {
            return rotation * Vector3::forward();
        }

        [[nodiscard]] Vector3 right() const {
            return rotation * Vector3::right();
        }

        [[nodiscard]] Vector3 up() const {
            return rotation * Vector3::up();
        }

        void look_at(const Vector3& target, const Vector3& world_up = Vector3::up()) {
            rotation = Matrix4::look_at(position, target, world_up).to_quaternion();
        }
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Transform> {
        static constexpr std::string_view name = "Transform";
        static constexpr bool is_component = true;
        static constexpr bool required = true;
        static constexpr auto fields = std::make_tuple(
            field("position", "Position", &components::Transform::position) | attr::Speed{0.1f},
            field("rotation", "Rotation", &components::Transform::rotation) | attr::Speed{0.5f},
            field("scale", "Scale", &components::Transform::scale) | attr::Speed{0.05f} | attr::Range{0.001f, 1000.f});
    };
} // namespace star

STAR_REGISTER_COMPONENT(star::components::Transform);
