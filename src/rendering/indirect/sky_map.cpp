#include "star/rendering/indirect/sky_map.hpp"

#include <algorithm>
#include <cmath>

#include "star/math/half.hpp"

namespace star::rendering {
    constexpr f32 PI = math::Constantsf::pi;

    static std::array<f32, 9> harmonics_of(const Vector3& d) {
        return {0.282095f,
                0.488603f * d.y,
                0.488603f * d.z,
                0.488603f * d.x,
                1.092548f * d.x * d.y,
                1.092548f * d.y * d.z,
                0.315392f * (3.0f * d.z * d.z - 1.0f),
                1.092548f * d.x * d.z,
                0.546274f * (d.x * d.x - d.y * d.y)};
    }

    SkyMap::SkyMap(const Color3& above, const Color3& below) : m_width(1), m_height(2), m_pixels{above, below} {
        const Vector3 middle = (above + below) * 0.5f;
        m_harmonics[0] = middle * (4.0f * PI * 0.282095f);
        m_harmonics[1] = (above - below) * (0.5f * 4.0f * PI / 3.0f * 0.488603f);
    }

    SkyMap::SkyMap(const u32 width, const u32 height, const std::span<const u16> half_floats, const f32 intensity)
        : m_width(width), m_height(height), m_pixels(static_cast<std::size_t>(width) * height) {
        for (u32 y = 0; y < height; ++y) {
            const f32 polar = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(height) * PI;
            const f32 solid_angle = 2.0f * PI * PI / static_cast<f32>(width * height) * std::sin(polar);
            for (u32 x = 0; x < width; ++x) {
                const std::size_t index = static_cast<std::size_t>(y) * width + x;
                auto& pixel = m_pixels[index];
                pixel = Vector3{math::from_half(half_floats[index * 4]), math::from_half(half_floats[index * 4 + 1]),
                                math::from_half(half_floats[index * 4 + 2])} *
                        intensity;
                const f32 turn = ((static_cast<f32>(x) + 0.5f) / static_cast<f32>(width) - 0.5f) * 2.0f * PI;
                project({std::sin(polar) * std::cos(turn), std::cos(polar), std::sin(polar) * std::sin(turn)}, pixel,
                        solid_angle);
            }
        }
    }

    void SkyMap::project(const Vector3& direction, const Vector3& radiance, const f32 solid_angle) {
        const auto basis = harmonics_of(direction);
        for (std::size_t i = 0; i < basis.size(); ++i)
            m_harmonics[i] += radiance * (basis[i] * solid_angle);
    }

    Vector3 SkyMap::radiance(const Vector3& direction) const {
        const f32 u = std::atan2(direction.z, direction.x) / (2.0f * PI) + 0.5f;
        const f32 v = std::acos(std::clamp(direction.y, -1.0f, 1.0f)) / PI;
        const u32 x = std::min(static_cast<u32>(u * static_cast<f32>(m_width)), m_width - 1);
        const u32 y = std::min(static_cast<u32>(v * static_cast<f32>(m_height)), m_height - 1);
        return m_pixels[static_cast<std::size_t>(y) * m_width + x];
    }

    Vector3 SkyMap::irradiance(const Vector3& normal) const {
        constexpr std::array<f32, 9> COSINE{1.0f,  2.0f / 3.0f, 2.0f / 3.0f, 2.0f / 3.0f, 0.25f,
                                            0.25f, 0.25f,       0.25f,       0.25f};
        const auto basis = harmonics_of(normal);
        Vector3 sum{0.0f, 0.0f, 0.0f};
        for (std::size_t i = 0; i < basis.size(); ++i)
            sum += m_harmonics[i] * (basis[i] * COSINE[i]);
        return {std::max(sum.x, 0.0f), std::max(sum.y, 0.0f), std::max(sum.z, 0.0f)};
    }
} // namespace star::rendering
