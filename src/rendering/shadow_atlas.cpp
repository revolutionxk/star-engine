#include "star/rendering/shadow_atlas.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "star/graphics/device.hpp"
#include "star/rendering/render_scene.hpp"

namespace star::rendering {
    constexpr u32 LOCAL_BLOCKS =
        (ShadowAtlas::WIDTH / ShadowAtlas::LOCAL_TILE) * (ShadowAtlas::WIDTH / ShadowAtlas::LOCAL_TILE);
    constexpr u32 BLOCKS_PER_ROW = ShadowAtlas::WIDTH / ShadowAtlas::LOCAL_TILE;
    constexpr u32 POINT_BLOCKS = 2;
    constexpr u32 POINT_TILE = ShadowAtlas::LOCAL_TILE / 2;
    constexpr f32 BORDER_TEXELS = 4.0f;

    static ShadowTile block_tile(const u32 block) {
        return {(block % BLOCKS_PER_ROW) * ShadowAtlas::LOCAL_TILE,
                ShadowAtlas::WIDTH + (block / BLOCKS_PER_ROW) * ShadowAtlas::LOCAL_TILE, ShadowAtlas::LOCAL_TILE};
    }

    static LocalShadow seen_from(const LightSnapshot& light, const u32 index, const Vector3& way, const f32 half_width,
                                 const ShadowTile& tile, const bool homogeneous_depth) {
        const Vector3 up = std::abs(way.y) > 0.99f ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{0.0f, 1.0f, 0.0f};
        const f32 size = static_cast<f32>(tile.size);
        const f32 widened = half_width * (1.0f + 2.0f * BORDER_TEXELS / size);
        const f32 closest = std::max(light.range * 0.005f, 0.05f);
        const auto projection =
            Matrix4::perspective(2.0f * std::atan(widened), 1.0f, closest, light.range, homogeneous_depth);
        return {projection * Matrix4::look_at(light.position, light.position + way, up), tile, index,
                2.0f * widened / size};
    }

    void ShadowAtlas::add_spot(const LightSnapshot& light, const u32 index, const u32 block,
                               const bool homogeneous_depth) {
        const f32 half_width = std::tan(radians(std::clamp(light.outer_cone_angle_deg, 1.0f, 80.0f)));
        m_locals.push_back(seen_from(light, index, light.direction, half_width, block_tile(block), homogeneous_depth));
    }

    void ShadowAtlas::add_point(const LightSnapshot& light, const u32 index, const u32 block,
                                const bool homogeneous_depth) {
        const std::array<Vector3, 6> ways{Vector3{1.0f, 0.0f, 0.0f}, Vector3{-1.0f, 0.0f, 0.0f},
                                          Vector3{0.0f, 1.0f, 0.0f}, Vector3{0.0f, -1.0f, 0.0f},
                                          Vector3{0.0f, 0.0f, 1.0f}, Vector3{0.0f, 0.0f, -1.0f}};
        for (u32 face = 0; face < ways.size(); ++face) {
            const auto [x, y, size] = block_tile(block + face / 4);
            const ShadowTile tile{x + (face % 2) * POINT_TILE, y + (face / 2 % 2) * POINT_TILE, POINT_TILE};
            m_locals.push_back(seen_from(light, index, ways[face], 1.0f, tile, homogeneous_depth));
        }
    }

    void ShadowAtlas::plan(const std::span<const LightSnapshot> lights, const Vector3& eye,
                           const bool homogeneous_depth) {
        m_locals.clear();

        std::vector<u32> casters;
        for (u32 i = 0; i < lights.size(); ++i)
            if (lights[i].cast_shadows && lights[i].type != LightSnapshot::Type::Directional &&
                lights[i].intensity > 0.0f)
                casters.push_back(i);
        std::ranges::stable_sort(casters, {},
                                 [&](const u32 i) { return (lights[i].position - eye).length() - lights[i].range; });

        u32 block = 0;
        for (const u32 i : casters) {
            const bool is_point = lights[i].type == LightSnapshot::Type::Point;
            if (block + (is_point ? POINT_BLOCKS : 1) > LOCAL_BLOCKS)
                continue;
            if (is_point)
                add_point(lights[i], i, block, homogeneous_depth);
            else
                add_spot(lights[i], i, block, homogeneous_depth);
            block += is_point ? POINT_BLOCKS : 1;
        }
    }

    Matrix4 ShadowAtlas::to_atlas(const Matrix4& view_proj, const ShadowTile& tile,
                                  const graphics::DeviceCaps& caps) const {
        const Vector2 atlas{static_cast<f32>(WIDTH), static_cast<f32>(height())};
        const f32 half = static_cast<f32>(tile.size) * 0.5f;
        const f32 x = static_cast<f32>(tile.x) + half;
        const f32 y = static_cast<f32>(tile.y) + half;

        Matrix4 place = Matrix4::identity();
        place(0, 0) = half / atlas.x;
        place(3, 0) = x / atlas.x;
        place(1, 1) = (caps.origin_bottom_left ? half : -half) / atlas.y;
        place(3, 1) = (caps.origin_bottom_left ? atlas.y - y : y) / atlas.y;
        if (caps.homogeneous_depth) {
            place(2, 2) = 0.5f;
            place(3, 2) = 0.5f;
        }
        return place * view_proj;
    }

    Vector4 ShadowAtlas::inside(const ShadowTile& tile, const graphics::DeviceCaps& caps) const {
        const f32 atlas_width = static_cast<f32>(WIDTH);
        const f32 atlas_height = static_cast<f32>(height());
        const f32 size = static_cast<f32>(tile.size);
        const f32 x = static_cast<f32>(tile.x);
        const f32 y = static_cast<f32>(caps.origin_bottom_left ? height() - tile.y - tile.size : tile.y);
        return {(x + 1.0f) / atlas_width, (y + 1.0f) / atlas_height, (x + size - 1.0f) / atlas_width,
                (y + size - 1.0f) / atlas_height};
    }
} // namespace star::rendering
