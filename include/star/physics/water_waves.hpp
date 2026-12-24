#pragma once

#include <array>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Water;
} // namespace star::components

namespace star::physics {
    struct WaterWave {
        Vector2 turns;
        f32 height{0.0f};
        f32 pace{0.0f};
    };

    class WaterWaves {
      public:
        static constexpr std::size_t COUNT = 4;

        explicit WaterWaves(const components::Water& water);

        [[nodiscard]] const std::array<WaterWave, COUNT>& all() const noexcept {
            return m_waves;
        }

        [[nodiscard]] f32 highest() const noexcept;
        [[nodiscard]] f32 height_at(const Vector2& place, f32 time) const;
        [[nodiscard]] Vector3 normal_at(const Vector2& place, f32 time) const;

      private:
        [[nodiscard]] Vector2 rest_of(const Vector2& place, f32 time) const;

        std::array<WaterWave, COUNT> m_waves;
        f32 m_choppiness;
    };
} // namespace star::physics
