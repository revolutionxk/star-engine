#pragma once

#include <array>
#include <span>
#include <vector>

#include "star/math/math.hpp"

namespace star::rendering {
    class SkyMap {
      public:
        SkyMap(const Color3& above, const Color3& below);
        SkyMap(u32 width, u32 height, std::span<const u16> half_floats, f32 intensity);

        [[nodiscard]] Vector3 radiance(const Vector3& direction) const;
        [[nodiscard]] Vector3 irradiance(const Vector3& normal) const;

      private:
        void project(const Vector3& direction, const Vector3& radiance, f32 solid_angle);

        u32 m_width{0};
        u32 m_height{0};
        std::vector<Vector3> m_pixels;
        std::array<Vector3, 9> m_harmonics{};
    };
} // namespace star::rendering
