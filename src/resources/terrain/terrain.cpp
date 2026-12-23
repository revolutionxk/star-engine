#include "star/resources/terrain/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include <zstd.h>

#include "../pack/byte_stream.hpp"

namespace star::resources {
    constexpr u32 FILE_MARK = 0x52455453;
    constexpr u32 FILE_VERSION = 1;
    constexpr u32 MOST_PATCHES = 64;
    constexpr u32 HALVINGS = 12;

    Terrain Terrain::flat(const u32 patches, const f32 height) {
        Terrain terrain;
        terrain.side = std::clamp(patches, 1u, MOST_PATCHES) * PATCH + 1;
        const auto count = static_cast<std::size_t>(terrain.side) * terrain.side;
        terrain.heights.assign(count, static_cast<u16>(std::clamp(height, 0.0f, 1.0f) * HIGHEST));
        terrain.paint.assign(count, {255, 0, 0, 0});
        terrain.patch_revisions.assign(static_cast<std::size_t>(terrain.patches()) * terrain.patches(), 0);
        return terrain;
    }

    TerrainArea Terrain::around(const Vector2& center, const f32 radius) const {
        const auto low = [](const f32 value) { return static_cast<u32>(std::max(std::floor(value), 0.0f)); };
        const auto high = [this](const f32 value) {
            return static_cast<u32>(std::clamp(std::ceil(value) + 1.0f, 0.0f, static_cast<f32>(side)));
        };
        return {low(center.x - radius), low(center.y - radius), high(center.x + radius), high(center.y + radius)};
    }

    f32 Terrain::height_at(const Vector2& place) const {
        const auto most = static_cast<f32>(side - 1);
        const f32 x = std::clamp(place.x, 0.0f, most);
        const f32 z = std::clamp(place.y, 0.0f, most);
        const u32 left = std::min(static_cast<u32>(x), side - 2);
        const u32 top = std::min(static_cast<u32>(z), side - 2);
        const f32 across = x - static_cast<f32>(left);
        const f32 down = z - static_cast<f32>(top);
        const f32 near_left = height(left, top);
        const f32 far_right = height(left + 1, top + 1);
        if (across > down) {
            const f32 near_right = height(left + 1, top);
            return near_left + (near_right - near_left) * across + (far_right - near_right) * down;
        }
        const f32 far_left = height(left, top + 1);
        return near_left + (far_left - near_left) * down + (far_right - far_left) * across;
    }

    void Terrain::touch(const TerrainArea& area) {
        if (area.is_empty())
            return;
        ++revision;
        const u32 count = patches();
        const auto first = [](const u32 sample) { return sample > 1 ? (sample - 2) / PATCH : 0; };
        const auto last = [count](const u32 sample) { return std::min(sample / PATCH, count - 1); };
        for (u32 z = first(area.top); z <= last(area.bottom); ++z)
            for (u32 x = first(area.left); x <= last(area.right); ++x)
                patch_revisions[static_cast<std::size_t>(z) * count + x] = revision;
    }

    Vector2 TerrainPlace::sample_under(const Vector3& place) const {
        const f32 samples = static_cast<f32>(terrain.side - 1) / size;
        return {(place.x - origin.x + size * 0.5f) * samples, (place.z - origin.z + size * 0.5f) * samples};
    }

    std::optional<Vector3> TerrainPlace::surface_under(const Vector3& place) const {
        const auto sample = sample_under(place);
        const auto most = static_cast<f32>(terrain.side - 1);
        if (terrain.side == 0 || sample.x < 0.0f || sample.y < 0.0f || sample.x > most || sample.y > most)
            return std::nullopt;
        return Vector3{place.x, origin.y + terrain.height_at(sample) * height, place.z};
    }

    Vector3 TerrainPlace::normal_under(const Vector3& place) const {
        const auto sample = sample_under(place);
        const f32 step = size / static_cast<f32>(terrain.side - 1);
        const auto rise = [&](const f32 x, const f32 z) {
            return (terrain.height_at({sample.x - x, sample.y - z}) - terrain.height_at({sample.x + x, sample.y + z})) *
                   height;
        };
        return Vector3{rise(1.0f, 0.0f), 2.0f * step, rise(0.0f, 1.0f)}.normalized();
    }

    std::optional<Vector3> TerrainPlace::hit_by(const Ray& ray, const f32 reach) const {
        if (terrain.side == 0)
            return std::nullopt;
        const Vector3 half{size * 0.5f, 0.0f, size * 0.5f};
        const auto entry = ray.intersect(AABB{origin - half, origin + half + Vector3{0.0f, height, 0.0f}});
        if (!entry || *entry > reach)
            return std::nullopt;

        const f32 step = size / static_cast<f32>(terrain.side - 1) * 0.5f;
        const auto above = [&](const f32 distance) -> std::optional<f32> {
            const auto place = ray.at(distance);
            const auto surface = surface_under(place);
            return surface ? std::optional{place.y - surface->y} : std::nullopt;
        };
        const f32 farthest = std::min(reach, *entry + size * 1.5f + height);
        f32 before = *entry;
        for (f32 distance = *entry; distance <= farthest; distance += step) {
            const auto gap = above(distance);
            if (gap && *gap <= 0.0f) {
                f32 low = before;
                f32 high = distance;
                for (u32 i = 0; i < HALVINGS; ++i) {
                    const f32 middle = (low + high) * 0.5f;
                    (above(middle).value_or(1.0f) > 0.0f ? low : high) = middle;
                }
                return ray.at(high);
            }
            before = distance;
        }
        return std::nullopt;
    }

    std::vector<u8> encode_terrain(const Terrain& terrain) {
        ByteWriter body;
        std::vector<u16> steps(terrain.heights.size());
        u16 last = 0;
        for (std::size_t i = 0; i < steps.size(); ++i)
            steps[i] = static_cast<u16>(terrain.heights[i] - std::exchange(last, terrain.heights[i]));
        body.write_array(steps);
        body.write_array(terrain.paint);
        const auto plain = body.take();

        std::vector<u8> packed(ZSTD_compressBound(plain.size()));
        packed.resize(ZSTD_compress(packed.data(), packed.size(), plain.data(), plain.size(), 6));
        ByteWriter out;
        out.write(FILE_MARK);
        out.write(FILE_VERSION);
        out.write(terrain.side);
        out.write_array(packed);
        return out.take();
    }

    std::optional<Terrain> decode_terrain(const std::span<const u8> bytes) {
        ByteReader in{bytes};
        u32 mark = 0;
        u32 version = 0;
        u32 side = 0;
        if (!in.read(mark) || mark != FILE_MARK || !in.read(version) || version != FILE_VERSION || !in.read(side) ||
            side <= Terrain::PATCH || side > MOST_PATCHES * Terrain::PATCH + 1 || (side - 1) % Terrain::PATCH != 0)
            return std::nullopt;

        auto terrain = Terrain::flat((side - 1) / Terrain::PATCH);
        const auto count = terrain.heights.size();
        std::vector<u8> plain(count * (sizeof(u16) + sizeof(Terrain::Paint)));
        const auto packed = bytes.subspan(3 * sizeof(u32));
        const auto size = ZSTD_decompress(plain.data(), plain.size(), packed.data(), packed.size());
        if (ZSTD_isError(size) != 0 || size != plain.size())
            return std::nullopt;
        ByteReader body{plain};
        if (!body.read_array(terrain.heights, static_cast<u32>(count)) ||
            !body.read_array(terrain.paint, static_cast<u32>(count)))
            return std::nullopt;
        u16 last = 0;
        for (auto& height : terrain.heights)
            height = last = static_cast<u16>(height + last);
        return terrain;
    }
} // namespace star::resources
