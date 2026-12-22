#pragma once
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

#include "aabb.hpp"
#include "matrix.hpp"
#include "vector2.hpp"
#include "vector3.hpp"

namespace star::math {
    template<std::floating_point T>
    struct RayT {
        Vector3T<T> origin;
        Vector3T<T> direction{Vector3T<T>::forward()};

        static RayT through_screen(const Matrix4T<T>& view_projection, const Vector2T<T>& place) {
            const auto to_world = view_projection.inversed();
            const T x = place.x * T(2) - T(1);
            const T y = T(1) - place.y * T(2);
            const auto start = to_world.transform_point({x, y, T(0)});
            return {start, (to_world.transform_point({x, y, T(0.9)}) - start).normalized()};
        }

        constexpr Vector3T<T> at(const T distance) const {
            return origin + direction * distance;
        }

        RayT transformed(const Matrix4T<T>& matrix) const {
            return {matrix.transform_point(origin), matrix.transform_direction(direction)};
        }

        std::optional<T> intersect(const AABBT<T>& box) const {
            T entry = T(0);
            T exit = std::numeric_limits<T>::max();
            for (int axis = 0; axis < 3; ++axis) {
                if (std::abs(direction[axis]) < T(1e-9)) {
                    if (origin[axis] < box.min[axis] || origin[axis] > box.max[axis])
                        return std::nullopt;
                    continue;
                }
                T from = (box.min[axis] - origin[axis]) / direction[axis];
                T to = (box.max[axis] - origin[axis]) / direction[axis];
                if (from > to)
                    std::swap(from, to);
                entry = std::max(entry, from);
                exit = std::min(exit, to);
                if (entry > exit)
                    return std::nullopt;
            }
            return entry;
        }

        std::optional<T> intersect(const Vector3T<T>& a, const Vector3T<T>& b, const Vector3T<T>& c) const {
            const auto ab = b - a;
            const auto ac = c - a;
            const auto across = direction.cross(ac);
            const T facing = ab.dot(across);
            if (facing == T(0))
                return std::nullopt;
            const auto from_a = origin - a;
            const auto up = from_a.cross(ab);
            const T u = from_a.dot(across) / facing;
            const T v = direction.dot(up) / facing;
            const T distance = ac.dot(up) / facing;
            return u >= T(0) && v >= T(0) && u + v <= T(1) && distance >= T(0) ? std::optional{distance} : std::nullopt;
        }

        std::optional<T> intersect_plane(const Vector3T<T>& point, const Vector3T<T>& normal) const {
            const T facing = direction.dot(normal);
            const T distance = (point - origin).dot(normal) / facing;
            return facing != T(0) && distance >= T(0) ? std::optional{distance} : std::nullopt;
        }
    };

    using Ray = RayT<float>;
    using Rayd = RayT<double>;
} // namespace star::math
