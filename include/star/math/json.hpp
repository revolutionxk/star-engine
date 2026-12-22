#pragma once

#include <nlohmann/json.hpp>

#include "math.hpp"

namespace star::math {
    template<std::floating_point T>
    void to_json(nlohmann::json& j, const Vector2T<T>& v) {
        j = {{"x", v.x}, {"y", v.y}};
    }

    template<std::floating_point T>
    void from_json(const nlohmann::json& j, Vector2T<T>& v) {
        v.x = j.value("x", v.x);
        v.y = j.value("y", v.y);
    }

    template<std::floating_point T>
    void to_json(nlohmann::json& j, const Vector3T<T>& v) {
        j = {{"x", v.x}, {"y", v.y}, {"z", v.z}};
    }

    template<std::floating_point T>
    void from_json(const nlohmann::json& j, Vector3T<T>& v) {
        v.x = j.value("x", v.x);
        v.y = j.value("y", v.y);
        v.z = j.value("z", v.z);
    }

    template<std::floating_point T>
    void to_json(nlohmann::json& j, const Vector4T<T>& v) {
        j = {{"x", v.x}, {"y", v.y}, {"z", v.z}, {"w", v.w}};
    }

    template<std::floating_point T>
    void from_json(const nlohmann::json& j, Vector4T<T>& v) {
        v.x = j.value("x", v.x);
        v.y = j.value("y", v.y);
        v.z = j.value("z", v.z);
        v.w = j.value("w", v.w);
    }

    inline void to_json(nlohmann::json& j, const PackedVector4& v) {
        j = {{"x", v.x}, {"y", v.y}, {"z", v.z}, {"w", v.w}};
    }

    inline void from_json(const nlohmann::json& j, PackedVector4& v) {
        v = j.get<Vector4T<f32>>();
    }

    template<std::floating_point T>
    void to_json(nlohmann::json& j, const QuaternionT<T>& q) {
        j = {{"x", q.x}, {"y", q.y}, {"z", q.z}, {"w", q.w}};
    }

    template<std::floating_point T>
    void from_json(const nlohmann::json& j, QuaternionT<T>& q) {
        q.x = j.value("x", q.x);
        q.y = j.value("y", q.y);
        q.z = j.value("z", q.z);
        q.w = j.value("w", q.w);
    }
} // namespace star::math
