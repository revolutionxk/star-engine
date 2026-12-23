#include "star/rendering/occlusion_buffer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace star::rendering {
    constexpr f32 CLEARLY_BEHIND = 1.001f;
    constexpr f32 SMALLEST_AREA = 1e-3f;
    constexpr f32 AROUND = 1.0f;

    static f32 along(const Vector4& row, const Vector3& point) noexcept {
        return row.x * point.x + row.y * point.y + row.z * point.z + row.w;
    }

    void OcclusionBuffer::begin(const Matrix4& view_proj, const f32 near_plane) {
        m_nearness.assign(std::size_t{WIDTH} * HEIGHT, 0.0f);
        const auto row = [&view_proj](const u32 i) {
            return Vector4{view_proj(0, i), view_proj(1, i), view_proj(2, i), view_proj(3, i)};
        };
        m_rows = {row(0), row(1), row(3)};
        m_near = std::max(near_plane, 1e-3f);
        m_is_empty = true;
    }

    OcclusionBuffer::Corner OcclusionBuffer::on_screen(const Vector3& clip) noexcept {
        const f32 nearness = 1.0f / clip.z;
        return {(clip.x * nearness * 0.5f + 0.5f) * static_cast<f32>(WIDTH),
                (0.5f - clip.y * nearness * 0.5f) * static_cast<f32>(HEIGHT), nearness};
    }

    void OcclusionBuffer::draw(const std::span<const graphics::Vertex> vertices, const std::span<const u32> indices,
                               const std::array<Vector4, 3>& rows, const bool is_mirrored, const bool is_double_sided) {
        std::array<Vector4, 3> place;
        for (std::size_t i = 0; i < place.size(); ++i) {
            const auto& view = m_rows[i];
            place[i] = rows[0] * view.x + rows[1] * view.y + rows[2] * view.z;
            place[i].w += view.w;
        }

        for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
            std::array<Vector3, 3> corners;
            u32 behind = 0;
            for (std::size_t k = 0; k < corners.size(); ++k) {
                const auto& point = vertices[indices[i + k]].position;
                corners[k] = {along(place[0], point), along(place[1], point), along(place[2], point)};
                behind += corners[k].z < m_near ? 1 : 0;
            }
            if (behind == corners.size())
                continue;
            if (is_mirrored)
                std::swap(corners[1], corners[2]);

            std::array<Vector3, 4> kept;
            u32 count = 0;
            if (behind == 0) {
                std::ranges::copy(corners, kept.begin());
                count = 3;
            } else {
                for (std::size_t k = 0; k < corners.size(); ++k) {
                    const auto& from = corners[k];
                    const auto& to = corners[(k + 1) % corners.size()];
                    if (from.z >= m_near)
                        kept[count++] = from;
                    if ((from.z < m_near) != (to.z < m_near))
                        kept[count++] = from.lerp(to, (m_near - from.z) / (to.z - from.z));
                }
            }
            const auto first = on_screen(kept[0]);
            for (u32 k = 2; k < count; ++k)
                fill(first, on_screen(kept[k - 1]), on_screen(kept[k]), is_double_sided);
        }
    }

    void OcclusionBuffer::fill(const Corner& a, const Corner& b, const Corner& c, const bool is_double_sided) {
        f32 area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::abs(area) < SMALLEST_AREA || (area < 0.0f && !is_double_sided))
            return;
        const f32 side = area < 0.0f ? -1.0f : 1.0f;
        area = std::abs(area);

        const auto pixel = [](const f32 value, const u32 most) {
            return static_cast<i32>(std::clamp(value, 0.0f, static_cast<f32>(most)));
        };
        const i32 left = pixel(std::floor(std::min({a.x, b.x, c.x})), WIDTH);
        const i32 right = pixel(std::ceil(std::max({a.x, b.x, c.x})), WIDTH);
        const i32 top = pixel(std::floor(std::min({a.y, b.y, c.y})), HEIGHT);
        const i32 bottom = pixel(std::ceil(std::max({a.y, b.y, c.y})), HEIGHT);
        if (left >= right || top >= bottom)
            return;

        struct Edge {
            f32 across;
            f32 down;
            f32 start;
        };

        const f32 x = static_cast<f32>(left) + 0.5f;
        const f32 y = static_cast<f32>(top) + 0.5f;
        const auto edge = [&](const Corner& from, const Corner& to) {
            const f32 across = -(to.y - from.y) * side;
            const f32 down = (to.x - from.x) * side;
            return Edge{across, down, across * (x - from.x) + down * (y - from.y)};
        };
        const auto at_a = edge(b, c);
        const auto at_b = edge(c, a);
        const auto at_c = edge(a, b);
        const auto mix = [&](const f32 of_a, const f32 of_b, const f32 of_c) {
            return (of_a * a.nearness + of_b * b.nearness + of_c * c.nearness) / area;
        };
        const f32 near_across = mix(at_a.across, at_b.across, at_c.across);
        const f32 near_down = mix(at_a.down, at_b.down, at_c.down);
        const f32 near_start = mix(at_a.start, at_b.start, at_c.start);

        const i32 width = right - left;
        for (i32 row = 0; row < bottom - top; ++row) {
            const auto down = static_cast<f32>(row);
            const f32 inside_a = at_a.start + at_a.down * down;
            const f32 inside_b = at_b.start + at_b.down * down;
            const f32 inside_c = at_c.start + at_c.down * down;
            const f32 near = near_start + near_down * down;
            f32* pixels = m_nearness.data() + static_cast<std::size_t>(top + row) * WIDTH + left;
            for (i32 column = 0; column < width; ++column) {
                const auto across = static_cast<f32>(column);
                const f32 least = std::min({inside_a + at_a.across * across, inside_b + at_b.across * across,
                                            inside_c + at_c.across * across});
                const f32 here = near + near_across * across;
                pixels[column] = least >= 0.0f && here > pixels[column] ? here : pixels[column];
            }
        }
        m_is_empty = false;
    }

    void OcclusionBuffer::finish() {
        for (u32 row = 0; row < ROWS; ++row)
            for (u32 column = 0; column < COLUMNS; ++column) {
                f32 farthest = std::numeric_limits<f32>::max();
                for (u32 y = 0; y < TILE; ++y) {
                    const f32* pixels = m_nearness.data() + std::size_t{row * TILE + y} * WIDTH + column * TILE;
                    farthest = std::min(farthest, *std::min_element(pixels, pixels + TILE));
                }
                m_farthest[std::size_t{row} * COLUMNS + column] = farthest;
            }
    }

    bool OcclusionBuffer::hides(const AABB& bounds) const {
        if (m_is_empty)
            return false;
        f32 left = std::numeric_limits<f32>::max();
        f32 top = left;
        f32 right = -left;
        f32 bottom = -left;
        f32 nearest = 0.0f;
        for (u32 i = 0; i < 8; ++i) {
            const Vector3 corner{(i & 1) != 0 ? bounds.max.x : bounds.min.x, (i & 2) != 0 ? bounds.max.y : bounds.min.y,
                                 (i & 4) != 0 ? bounds.max.z : bounds.min.z};
            const Vector3 clip{along(m_rows[0], corner), along(m_rows[1], corner), along(m_rows[2], corner)};
            if (clip.z < m_near)
                return false;
            const auto [x, y, nearness] = on_screen(clip);
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = std::max(bottom, y);
            nearest = std::max(nearest, nearness);
        }
        const auto pixel = [](const f32 value, const u32 most) {
            return static_cast<u32>(std::clamp(value, 0.0f, static_cast<f32>(most)));
        };
        const u32 first_x = pixel(left - AROUND, WIDTH);
        const u32 last_x = pixel(right + AROUND + 1.0f, WIDTH);
        const u32 first_y = pixel(top - AROUND, HEIGHT);
        const u32 last_y = pixel(bottom + AROUND + 1.0f, HEIGHT);
        if (first_x >= last_x || first_y >= last_y)
            return false;

        const f32 needed = nearest * CLEARLY_BEHIND;
        for (u32 row = first_y / TILE; row <= (last_y - 1) / TILE; ++row)
            for (u32 column = first_x / TILE; column <= (last_x - 1) / TILE; ++column) {
                if (m_farthest[std::size_t{row} * COLUMNS + column] > needed)
                    continue;
                const u32 end_x = std::min((column + 1) * TILE, last_x);
                const u32 end_y = std::min((row + 1) * TILE, last_y);
                for (u32 y = std::max(row * TILE, first_y); y < end_y; ++y)
                    for (u32 x = std::max(column * TILE, first_x); x < end_x; ++x)
                        if (m_nearness[std::size_t{y} * WIDTH + x] <= needed)
                            return false;
            }
        return true;
    }
} // namespace star::rendering
