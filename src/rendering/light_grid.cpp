#include "star/rendering/light_grid.hpp"

#include <algorithm>
#include <cmath>

namespace star::rendering {
    constexpr f32 NEAREST_DEPTH = 0.05f;
    constexpr f32 SHORTEST_REACH = 8.0f;
    constexpr u32 MOST_LIGHTS_PER_CELL = 255;
    constexpr u32 MOST_ENTRIES = 65535;

    struct CellSpan {
        u32 first{1};
        u32 last{0};
    };

    static CellSpan cells_between(const f32 low, const f32 high, const f32 focal, const f32 near_depth,
                                  const f32 far_depth, const u32 cells) {
        const f32 from = low * focal / (low < 0.0f ? near_depth : far_depth);
        const f32 to = high * focal / (high > 0.0f ? near_depth : far_depth);
        if (to < -1.0f || from > 1.0f)
            return {};
        const auto cell_of = [cells](const f32 ndc) {
            const f32 cell = (ndc * 0.5f + 0.5f) * static_cast<f32>(cells);
            return static_cast<u32>(std::clamp(cell, 0.0f, static_cast<f32>(cells - 1)));
        };
        return {cell_of(from), cell_of(to)};
    }

    LightGrid::LightGrid(graphics::Device& device)
        : m_texture(device, graphics::TextureFormat::RGBA32F, sizeof(Vector4), "Lights") {}

    u32 LightGrid::slice_at(const f32 depth) const {
        const f32 slice = std::log2(std::max(depth, 1.0f)) * m_slices_per_octave;
        return std::min(static_cast<u32>(slice), SLICES - 1);
    }

    f32 LightGrid::slice_start(const u32 slice) const {
        return slice == 0 ? NEAREST_DEPTH : std::exp2(static_cast<f32>(slice) / m_slices_per_octave);
    }

    void LightGrid::add(const u32 light, const Vector3& center, const f32 radius, const Matrix4& projection) {
        const f32 depth = -center.z;
        if (depth + radius < NEAREST_DEPTH)
            return;

        for (u32 slice = slice_at(depth - radius); slice <= slice_at(depth + radius); ++slice) {
            const f32 start = slice_start(slice);
            const f32 end = std::max(slice_start(slice + 1), start);
            const f32 off = std::clamp(depth, start, end) - depth;
            const f32 across = std::sqrt(std::max(radius * radius - off * off, 0.0f));
            const auto columns =
                cells_between(center.x - across, center.x + across, projection(0, 0), start, end, COLUMNS);
            const auto rows = cells_between(center.y - across, center.y + across, projection(1, 1), start, end, ROWS);
            for (u32 row = rows.first; row <= rows.last; ++row)
                for (u32 column = columns.first; column <= columns.last; ++column) {
                    const u32 cell = column + (row + slice * ROWS) * COLUMNS;
                    if (m_counts[cell] == MOST_LIGHTS_PER_CELL || m_entries.size() == MOST_ENTRIES)
                        continue;
                    ++m_counts[cell];
                    m_entries.push_back({cell, light});
                }
        }
    }

    void LightGrid::build(const std::span<const Vector4> table, const std::span<const LightBounds> lights,
                          const u32 first_light, const Matrix4& view, const Matrix4& projection) {
        m_counts.fill(0);
        m_entries.clear();

        f32 reach = SHORTEST_REACH;
        for (const auto& light : lights)
            reach = std::max(reach, light.radius - view.transform_point(light.center).z);
        m_slices_per_octave = static_cast<f32>(SLICES) / std::log2(reach);

        for (u32 i = 0; i < lights.size(); ++i)
            add(first_light + i, view.transform_point(lights[i].center), lights[i].radius, projection);

        const std::size_t numbers = CELLS + m_entries.size();
        m_data.assign(table.begin(), table.end());
        m_data.resize(table.size() + (numbers + 3) / 4, Vector4{0.0f, 0.0f, 0.0f, 0.0f});
        auto* grid = &m_data[table.size()].x;

        std::array<u32, CELLS> next{};
        u32 offset = 0;
        for (u32 cell = 0; cell < CELLS; ++cell) {
            next[cell] = offset;
            grid[cell] = static_cast<f32>(offset * 256 + m_counts[cell]);
            offset += m_counts[cell];
        }
        for (const auto& [cell, light] : m_entries)
            grid[CELLS + next[cell]++] = static_cast<f32>(light);
        m_first_grid_texel = static_cast<u32>(table.size());
        m_texture.upload(m_data);
    }
} // namespace star::rendering
