#include "ground_growth.hpp"

#include <algorithm>
#include <cmath>

namespace star::scene {
    using components::GroundLayer;

    constexpr f32 SLOPE_EDGE = 6.0f;
    constexpr f32 CLIFF_EDGE = 0.08f;

    static f32 flatness_of(const f32 degrees) {
        return std::cos(radians(std::clamp(degrees, 0.0f, 90.0f)));
    }

    static f32 smooth(const f32 from, const f32 to, const f32 value) {
        const f32 share = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
        return share * share * (3.0f - 2.0f * share);
    }

    GroundGrowth::GroundGrowth(const resources::Terrain& terrain, const components::Terrain& land,
                               const GroundLayer grows_on, const f32 steepest)
        : m_terrain(terrain), m_grows_on(grows_on), m_height(land.height),
          m_step(land.size / static_cast<f32>(terrain.side - 1)), m_bare_from(flatness_of(steepest)),
          m_full_from(flatness_of(steepest - SLOPE_EDGE)), m_cliffs_from(flatness_of(land.cliffs_from)) {}

    f32 GroundGrowth::at(const u32 x, const u32 z) const {
        const u32 last = m_terrain.side - 1;
        const auto rise = [this](const u32 from_x, const u32 from_z, const u32 to_x, const u32 to_z) {
            return (m_terrain.height(to_x, to_z) - m_terrain.height(from_x, from_z)) * m_height /
                   static_cast<f32>(std::max(to_x - from_x, to_z - from_z));
        };
        const f32 across = rise(x > 0 ? x - 1 : 0, z, std::min(x + 1, last), z);
        const f32 down = rise(x, z > 0 ? z - 1 : 0, x, std::min(z + 1, last));
        const f32 flatness = m_step / std::sqrt(across * across + down * down + m_step * m_step);
        const f32 grows = m_full_from > m_bare_from ? smooth(m_bare_from, m_full_from, flatness) : 1.0f;
        if (m_grows_on == GroundLayer::Everywhere || grows <= 0.0f)
            return grows;
        const auto layer = static_cast<std::size_t>(m_grows_on) - 1;
        const f32 painted = static_cast<f32>(m_terrain.paint[m_terrain.index(x, z)][layer]) / 255.0f;
        const f32 cliff = m_grows_on == GroundLayer::Second
                              ? 1.0f
                              : smooth(m_cliffs_from - CLIFF_EDGE, m_cliffs_from + CLIFF_EDGE, flatness);
        return grows * smooth(0.35f, 0.7f, painted * cliff);
    }
} // namespace star::scene
