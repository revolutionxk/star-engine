#include <algorithm>
#include <cmath>
#include <memory>

#include <stb_image.h>

#include "star/resources/terrain/terrain.hpp"

namespace star::resources {
    constexpr u32 OCTAVES = 7;

    static f32 chance(const i32 x, const i32 z, const u32 seed) {
        u32 mixed = static_cast<u32>(x) * 374761393u + static_cast<u32>(z) * 668265263u + seed * 2246822519u;
        mixed = (mixed ^ (mixed >> 13)) * 1274126177u;
        mixed ^= mixed >> 16;
        return static_cast<f32>(mixed & 0xFFFFFFu) / static_cast<f32>(0xFFFFFFu);
    }

    static f32 waves(const f32 x, const f32 z, const u32 seed) {
        const f32 left = std::floor(x);
        const f32 top = std::floor(z);
        const auto ease = [](const f32 t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
        const f32 across = ease(x - left);
        const f32 down = ease(z - top);
        const auto at = [&](const i32 dx, const i32 dz) {
            return chance(static_cast<i32>(left) + dx, static_cast<i32>(top) + dz, seed);
        };
        return std::lerp(std::lerp(at(0, 0), at(1, 0), across), std::lerp(at(0, 1), at(1, 1), across), down);
    }

    void raise_hills(Terrain& terrain, const HillStyle& style) {
        const auto side = static_cast<f32>(terrain.side - 1);
        for (u32 z = 0; z < terrain.side; ++z)
            for (u32 x = 0; x < terrain.side; ++x) {
                const f32 u = static_cast<f32>(x) / side * 5.0f;
                const f32 v = static_cast<f32>(z) / side * 5.0f;
                const f32 bend = waves(u * 0.7f, v * 0.7f, style.seed + 91) * 1.6f;
                f32 rolling = 0.0f;
                f32 ridges = 0.0f;
                f32 size = 0.5f;
                f32 whole = 0.0f;
                f32 weight = 1.0f;
                for (u32 octave = 0; octave < OCTAVES; ++octave) {
                    const f32 frequency = std::exp2(static_cast<f32>(octave));
                    const f32 wave = waves((u + bend) * frequency, (v - bend) * frequency, style.seed + octave * 17);
                    rolling += wave * size;
                    const f32 ridge = 1.0f - std::abs(wave * 2.0f - 1.0f);
                    weight = std::clamp(ridge * ridge * weight * 1.8f, 0.0f, 1.0f);
                    ridges += weight * size;
                    whole += size;
                    size *= std::lerp(0.3f, 0.6f, style.roughness);
                }
                rolling /= whole;
                ridges /= whole;
                const f32 where =
                    math::smoothstep(0.35f, 0.75f, waves(u * 0.5f + 7.0f, v * 0.5f + 3.0f, style.seed + 7));
                const f32 low = std::pow(rolling, 1.0f + style.flatness * 3.0f) * style.hills;
                const f32 height = low + ridges * where * style.mountains;
                terrain.heights[terrain.index(x, z)] =
                    static_cast<u16>(std::clamp(height, 0.0f, 1.0f) * Terrain::HIGHEST);
            }
        terrain.touch(terrain.whole());
    }

    Result<Terrain, AssetError> terrain_from_image(const std::span<const u8> bytes) {
        i32 width = 0;
        i32 depth = 0;
        i32 channels = 0;
        const std::unique_ptr<stbi_us, decltype(&stbi_image_free)> pixels{
            stbi_load_16_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &depth, &channels, 1),
            &stbi_image_free};
        if (!pixels || width < 2 || depth < 2)
            return fail(AssetError::Malformed, {}, stbi_failure_reason());

        const auto largest = static_cast<u32>(std::max(width, depth));
        auto terrain = Terrain::flat((largest + Terrain::PATCH - 2) / Terrain::PATCH);
        const auto pixel = [&](const i32 x, const i32 z) {
            return static_cast<f32>(
                pixels.get()[static_cast<std::size_t>(std::min(z, depth - 1)) * width + std::min(x, width - 1)]);
        };
        for (u32 z = 0; z < terrain.side; ++z)
            for (u32 x = 0; x < terrain.side; ++x) {
                const f32 across =
                    static_cast<f32>(x) / static_cast<f32>(terrain.side - 1) * static_cast<f32>(width - 1);
                const f32 down = static_cast<f32>(z) / static_cast<f32>(terrain.side - 1) * static_cast<f32>(depth - 1);
                const auto left = static_cast<i32>(across);
                const auto top = static_cast<i32>(down);
                const f32 near = std::lerp(pixel(left, top), pixel(left + 1, top), across - static_cast<f32>(left));
                const f32 far =
                    std::lerp(pixel(left, top + 1), pixel(left + 1, top + 1), across - static_cast<f32>(left));
                terrain.heights[terrain.index(x, z)] =
                    static_cast<u16>(std::lerp(near, far, down - static_cast<f32>(top)));
            }
        terrain.touch(terrain.whole());
        return terrain;
    }
} // namespace star::resources
