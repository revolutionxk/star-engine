#include "star/physics/water_waves.hpp"

#include <algorithm>
#include <cmath>

#include "star/physics/components/water.hpp"

namespace star::physics {
    constexpr f32 GRAVITY = 9.81f;
    constexpr u32 REFINEMENTS = 3;

    struct WaveShape {
        f32 share;
        f32 length;
        f32 turn;
    };

    constexpr std::array<WaveShape, WaterWaves::COUNT> SHAPES{
        {{0.5f, 1.0f, 0.0f}, {0.26f, 0.63f, 27.0f}, {0.15f, 0.41f, -39.0f}, {0.09f, 0.24f, 64.0f}}};

    WaterWaves::WaterWaves(const components::Water& water) : m_waves(), m_choppiness(water.choppiness) {
        for (std::size_t i = 0; i < COUNT; ++i) {
            const auto& [share, length, turn] = SHAPES[i];
            const f32 angle = radians(water.direction + turn);
            const f32 turns = radians(360.0f) / std::max(water.wave_length * length, 0.05f);
            m_waves[i] = {.turns = Vector2{std::cos(angle), std::sin(angle)} * turns,
                          .height = water.wave_height * 0.5f * share,
                          .pace = std::sqrt(GRAVITY * turns)};
        }
    }

    f32 WaterWaves::highest() const noexcept {
        f32 sum = 0.0f;
        for (const auto& wave : m_waves)
            sum += wave.height;
        return sum;
    }

    static f32 phase_of(const WaterWave& wave, const Vector2& rest, const f32 time) {
        return wave.turns.x * rest.x + wave.turns.y * rest.y - wave.pace * time;
    }

    Vector2 WaterWaves::rest_of(const Vector2& place, const f32 time) const {
        Vector2 rest = place;
        for (u32 i = 0; i < REFINEMENTS; ++i) {
            Vector2 moved{0.0f, 0.0f};
            for (const auto& wave : m_waves)
                moved = moved +
                        wave.turns.normalized() * (m_choppiness * wave.height * std::cos(phase_of(wave, rest, time)));
            rest = place - moved;
        }
        return rest;
    }

    f32 WaterWaves::height_at(const Vector2& place, const f32 time) const {
        const Vector2 rest = rest_of(place, time);
        f32 height = 0.0f;
        for (const auto& wave : m_waves)
            height += wave.height * std::sin(phase_of(wave, rest, time));
        return height;
    }

    Vector3 WaterWaves::normal_at(const Vector2& place, const f32 time) const {
        const Vector2 rest = rest_of(place, time);
        Vector3 normal = Vector3::up();
        for (const auto& wave : m_waves) {
            const f32 phase = phase_of(wave, rest, time);
            normal.x -= wave.turns.x * wave.height * std::cos(phase);
            normal.z -= wave.turns.y * wave.height * std::cos(phase);
            normal.y -= m_choppiness * wave.turns.length() * wave.height * std::sin(phase);
        }
        return normal.normalized();
    }
} // namespace star::physics
