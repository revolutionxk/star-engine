#pragma once

#include "star/scene/components/terrain.hpp"

namespace star::scene {
    class GroundGrowth {
      public:
        GroundGrowth(const resources::Terrain& terrain, const components::Terrain& land,
                     components::GroundLayer grows_on, f32 steepest);

        [[nodiscard]] f32 at(u32 x, u32 z) const;

      private:
        const resources::Terrain& m_terrain;
        components::GroundLayer m_grows_on;
        f32 m_height;
        f32 m_step;
        f32 m_bare_from;
        f32 m_full_from;
        f32 m_cliffs_from;
    };
} // namespace star::scene
