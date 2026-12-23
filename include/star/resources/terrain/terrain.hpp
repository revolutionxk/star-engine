#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/resources/asset_error.hpp"

namespace star::resources {
    struct TerrainArea {
        u32 left{0};
        u32 top{0};
        u32 right{0};
        u32 bottom{0};

        [[nodiscard]] bool is_empty() const noexcept {
            return left >= right || top >= bottom;
        }
    };

    struct Terrain {
        static constexpr u32 LAYERS = 4;
        static constexpr u32 PATCH = 64;
        static constexpr f32 HIGHEST = 65535.0f;

        using Paint = std::array<u8, LAYERS>;

        u32 side{0};
        std::vector<u16> heights;
        std::vector<Paint> paint;
        std::vector<u32> patch_revisions;
        u32 revision{0};

        [[nodiscard]] static Terrain flat(u32 patches, f32 height = 0.0f);

        [[nodiscard]] u32 patches() const noexcept {
            return side > 0 ? (side - 1) / PATCH : 0;
        }

        [[nodiscard]] std::size_t index(const u32 x, const u32 z) const noexcept {
            return static_cast<std::size_t>(z) * side + x;
        }

        [[nodiscard]] f32 height(const u32 x, const u32 z) const noexcept {
            return static_cast<f32>(heights[index(x, z)]) / HIGHEST;
        }

        [[nodiscard]] TerrainArea whole() const noexcept {
            return {0, 0, side, side};
        }

        [[nodiscard]] TerrainArea around(const Vector2& center, f32 radius) const;
        [[nodiscard]] f32 height_at(const Vector2& place) const;
        void touch(const TerrainArea& area);
    };

    struct TerrainPlace {
        const Terrain& terrain;
        Vector3 origin;
        f32 size;
        f32 height;

        [[nodiscard]] Vector2 sample_under(const Vector3& place) const;
        [[nodiscard]] std::optional<Vector3> surface_under(const Vector3& place) const;
        [[nodiscard]] Vector3 normal_under(const Vector3& place) const;
        [[nodiscard]] std::optional<Vector3> hit_by(const Ray& ray, f32 reach) const;
    };

    struct HillStyle {
        u32 seed{1};
        f32 hills{0.35f};
        f32 mountains{0.5f};
        f32 roughness{0.45f};
        f32 flatness{0.35f};
    };

    void raise_hills(Terrain& terrain, const HillStyle& style);
    [[nodiscard]] Result<Terrain, AssetError> terrain_from_image(std::span<const u8> bytes);

    [[nodiscard]] std::vector<u8> encode_terrain(const Terrain& terrain);
    [[nodiscard]] std::optional<Terrain> decode_terrain(std::span<const u8> bytes);
} // namespace star::resources
