#include "star/rendering/indirect/light_probes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

#include "star/rendering/indirect/sky_map.hpp"
#include "star/rendering/indirect/trace_scene.hpp"

namespace star::rendering {
    constexpr u32 RAYS = 64;
    constexpr f32 FARTHEST = 2000.0f;
    constexpr std::size_t RARE_RAYS = 2;
    constexpr f32 RARE_RAY_LIMIT = 24.0f;
    constexpr f32 SMALLEST_GLOW = 0.001f;
    constexpr f32 FULL_GLOW = 0.004f;
    constexpr f32 MOST_BACKS = 0.25f;
    constexpr f32 LARGEST_OFFSET = 0.45f;
    constexpr u32 MOST_MOVES = 5;
    constexpr u32 FIRST_BOUNCES = 8;
    constexpr u32 LONGEST_MEMORY = 32;
    constexpr u32 DOUBTED_SAMPLES = 4;
    constexpr f32 READY_SAMPLES = 4.0f;
    constexpr f32 NORMAL_BIAS = 0.2f;
    constexpr f32 EYE_BIAS = 0.15f;

    static Vector3 unfolded(const f32 u, const f32 v) {
        const f32 x = u * 2.0f - 1.0f;
        const f32 y = v * 2.0f - 1.0f;
        Vector3 n{x, y, 1.0f - std::abs(x) - std::abs(y)};
        const f32 t = std::max(-n.z, 0.0f);
        n.x += n.x >= 0.0f ? -t : t;
        n.y += n.y >= 0.0f ? -t : t;
        return n.normalized();
    }

    static Vector2 folded(const Vector3& direction) {
        const f32 size = std::abs(direction.x) + std::abs(direction.y) + std::abs(direction.z);
        f32 x = direction.x / size;
        f32 y = direction.y / size;
        if (direction.z < 0.0f) {
            const f32 across = (1.0f - std::abs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
            y = (1.0f - std::abs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
            x = across;
        }
        return {x * 0.5f + 0.5f, y * 0.5f + 0.5f};
    }

    static f32 fiftieth_power(const f32 value) {
        const f32 second = value * value;
        const f32 fourth = second * second;
        const f32 sixteenth = fourth * fourth * fourth * fourth;
        return sixteenth * sixteenth * sixteenth * second;
    }

    template<u32 Side>
    struct Texels {
        static constexpr u32 COUNT = Side * Side;
        using Numbers = std::array<f32, COUNT>;

        Numbers x;
        Numbers y;
        Numbers z;

        Texels() {
            for (u32 i = 0; i < COUNT; ++i) {
                const auto way = unfolded((static_cast<f32>(i % Side) + 0.5f) / static_cast<f32>(Side),
                                          (static_cast<f32>(i / Side) + 0.5f) / static_cast<f32>(Side));
                x[i] = way.x;
                y[i] = way.y;
                z[i] = way.z;
            }
        }
    };

    struct GatheredLight {
        using Numbers = Texels<LightProbes::IRRADIANCE_SIDE>::Numbers;

        Numbers red{};
        Numbers green{};
        Numbers blue{};
        Numbers weights{};

        void add(const Vector3& way, const Vector3& color) {
            static const Texels<LightProbes::IRRADIANCE_SIDE> texels;
            for (u32 i = 0; i < LightProbes::IRRADIANCE_TEXELS; ++i) {
                const f32 facing = texels.x[i] * way.x + texels.y[i] * way.y + texels.z[i] * way.z;
                const f32 weight = facing > 0.0f ? facing : 0.0f;
                red[i] += color.x * weight;
                green[i] += color.y * weight;
                blue[i] += color.z * weight;
                weights[i] += weight;
            }
        }
    };

    struct GatheredDistance {
        using Numbers = Texels<LightProbes::DISTANCE_SIDE>::Numbers;

        Numbers means{};
        Numbers squares{};
        Numbers weights{};

        void add(const Vector3& way, const f32 distance) {
            static const Texels<LightProbes::DISTANCE_SIDE> texels;
            const f32 square = distance * distance;
            for (u32 i = 0; i < LightProbes::DISTANCE_TEXELS; ++i) {
                const f32 facing = texels.x[i] * way.x + texels.y[i] * way.y + texels.z[i] * way.z;
                const f32 weight = fiftieth_power(facing > 0.0f ? facing : 0.0f);
                means[i] += distance * weight;
                squares[i] += square * weight;
                weights[i] += weight;
            }
        }
    };

    template<u32 Side, typename T>
    static T smooth_texel(const std::span<const T> texels, const Vector3& direction) {
        const auto place = folded(direction);
        const f32 x = place.x * static_cast<f32>(Side) - 0.5f;
        const f32 y = place.y * static_cast<f32>(Side) - 0.5f;
        const auto low_x = static_cast<i32>(std::floor(x));
        const auto low_y = static_cast<i32>(std::floor(y));
        const auto texel = [&](i32 column, i32 row) {
            constexpr auto LAST = static_cast<i32>(Side) - 1;
            if (column < 0 || column > LAST) {
                column = std::clamp(column, 0, LAST);
                row = LAST - row;
            }
            if (row < 0 || row > LAST) {
                row = std::clamp(row, 0, LAST);
                column = LAST - column;
            }
            return texels[static_cast<std::size_t>(row * static_cast<i32>(Side) + column)];
        };
        const f32 right = x - static_cast<f32>(low_x);
        const f32 down = y - static_cast<f32>(low_y);
        return (texel(low_x, low_y) * (1.0f - right) + texel(low_x + 1, low_y) * right) * (1.0f - down) +
               (texel(low_x, low_y + 1) * (1.0f - right) + texel(low_x + 1, low_y + 1) * right) * down;
    }

    class Dice {
      public:
        explicit Dice(const u32 seed) : m_state(seed * 747796405u + 2891336453u) {}

        f32 roll() {
            m_state = m_state * 747796405u + 2891336453u;
            const u32 word = ((m_state >> ((m_state >> 28) + 4)) ^ m_state) * 277803737u;
            return static_cast<f32>((word >> 22 ^ word) >> 8) * 0x1p-24f;
        }

      private:
        u32 m_state;
    };

    static Quaternion random_turn(Dice& dice) {
        const f32 a = dice.roll();
        const f32 b = dice.roll() * math::Constantsf::two_pi;
        const f32 c = dice.roll() * math::Constantsf::two_pi;
        const f32 low = std::sqrt(1.0f - a);
        const f32 high = std::sqrt(a);
        return {low * std::sin(b), low * std::cos(b), high * std::sin(c), high * std::cos(c)};
    }

    static Vector3 spread(const u32 index) {
        constexpr f32 GOLDEN_ANGLE = 2.39996323f;
        const f32 y = 1.0f - (2.0f * static_cast<f32>(index) + 1.0f) / static_cast<f32>(RAYS);
        const f32 radius = std::sqrt(std::max(1.0f - y * y, 0.0f));
        const f32 angle = static_cast<f32>(index) * GOLDEN_ANGLE;
        return {radius * std::cos(angle), y, radius * std::sin(angle)};
    }

    static f32 brightest_part(const Vector3& color) {
        return std::max({color.x, color.y, color.z});
    }

    static f32 glow_seen(const f32 radius, const f32 distance) {
        const f32 share_of_sphere = radius * radius / (4.0f * distance * distance);
        return math::smoothstep(SMALLEST_GLOW, FULL_GLOW, share_of_sphere);
    }

    static void tame_rare_rays(const std::span<Vector3> colors) {
        std::array<f32, RAYS> sizes{};
        std::ranges::transform(colors, sizes.begin(), brightest_part);
        const auto used = std::span{sizes}.first(colors.size());
        if (used.size() <= RARE_RAYS)
            return;
        std::ranges::nth_element(used, used.end() - RARE_RAYS);
        const auto common = used.first(used.size() - RARE_RAYS);
        const f32 limit =
            RARE_RAY_LIMIT * std::accumulate(common.begin(), common.end(), 0.0f) / static_cast<f32>(common.size());
        for (auto& color : colors)
            if (const f32 size = brightest_part(color); size > limit)
                color = color * (limit / size);
    }

    void LightProbes::reset(std::vector<ProbeVolume> volumes) {
        m_volumes = std::move(volumes);
        u32 count = 0;
        for (const auto& volume : m_volumes)
            count += volume.probe_count();
        m_probes.assign(count, {});
        m_irradiance.assign(static_cast<std::size_t>(count) * IRRADIANCE_TEXELS, {});
        m_distances.assign(static_cast<std::size_t>(count) * DISTANCE_TEXELS, {});
    }

    void LightProbes::doubt(const Disturbance& disturbance) {
        for (const auto& volume : m_volumes)
            for (u32 index = volume.first_probe; index < volume.first_probe + volume.probe_count(); ++index) {
                const Vector3 place = grid_place(volume, index);
                const auto reaches = [&](const Disturbance::Place& changed) {
                    const f32 radius = changed.radius + volume.spacing;
                    return place.distance_squared_to(changed.center) <= radius * radius;
                };
                if (!disturbance.is_everywhere && std::ranges::none_of(disturbance.places, reaches))
                    continue;
                auto& probe = m_probes[index];
                probe.samples = std::min(probe.samples, DOUBTED_SAMPLES);
                if (disturbance.has_new_shapes)
                    probe.moves = 0;
            }
    }

    bool LightProbes::is_settled() const {
        return is_settled(0, count());
    }

    bool LightProbes::is_settled(const u32 first, const u32 count) const {
        return std::ranges::all_of(std::span{m_probes}.subspan(first, count),
                                   [](const Probe& probe) { return probe.samples >= SETTLED; });
    }

    f32 LightProbes::distance_to(const Vector3& place, const u32 first, const u32 count) const {
        f32 nearest = std::numeric_limits<f32>::max();
        for (u32 probe = first; probe < first + count; ++probe)
            nearest = std::min(nearest, grid_place(volume_of(probe), probe).distance_squared_to(place));
        return std::sqrt(nearest);
    }

    f32 LightProbes::readiness() const {
        const auto least = std::ranges::min_element(m_probes, {}, &Probe::samples);
        return least == m_probes.end() ? 0.0f : std::min(static_cast<f32>(least->samples) / READY_SAMPLES, 1.0f);
    }

    static f32 share_of_sample(const u32 samples_before) {
        const u32 memory = samples_before < FIRST_BOUNCES ? samples_before + 1 : samples_before - FIRST_BOUNCES + 2;
        return 1.0f / static_cast<f32>(std::min(memory, LONGEST_MEMORY));
    }

    std::span<const Vector3> LightProbes::irradiance_of(const u32 probe) const {
        return std::span{m_irradiance}.subspan(static_cast<std::size_t>(probe) * IRRADIANCE_TEXELS, IRRADIANCE_TEXELS);
    }

    std::span<const Vector2> LightProbes::distances_of(const u32 probe) const {
        return std::span{m_distances}.subspan(static_cast<std::size_t>(probe) * DISTANCE_TEXELS, DISTANCE_TEXELS);
    }

    const ProbeVolume& LightProbes::volume_of(const u32 probe) const {
        const auto after = std::ranges::upper_bound(m_volumes, probe, {}, &ProbeVolume::first_probe);
        return *std::prev(after);
    }

    Vector3 LightProbes::grid_place(const ProbeVolume& volume, const u32 probe) const {
        const u32 index = probe - volume.first_probe;
        const u32 x = index % volume.counts[0];
        const u32 y = index / volume.counts[0] % volume.counts[1];
        const u32 z = index / (volume.counts[0] * volume.counts[1]);
        return volume.origin + Vector3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * volume.spacing;
    }

    std::optional<Vector3> LightProbes::irradiance_at(const Vector3& place, const Vector3& normal,
                                                      const Vector3& to_eye) const {
        for (const auto& volume : m_volumes) {
            const Vector3 biased = place + (normal * NORMAL_BIAS + to_eye * EYE_BIAS) * volume.spacing;
            const Vector3 cell = (biased - volume.origin) / volume.spacing;
            std::array<u32, 3> low{};
            std::array<f32, 3> part{};
            bool is_inside = true;
            for (int axis = 0; axis < 3; ++axis) {
                const auto last = static_cast<f32>(volume.counts[static_cast<std::size_t>(axis)] - 1);
                is_inside = is_inside && cell[axis] > -1.5f && cell[axis] < last + 1.5f;
                const f32 clamped = std::clamp(cell[axis], 0.0f, last);
                const f32 whole = std::min(std::floor(clamped), last - 1.0f);
                low[static_cast<std::size_t>(axis)] = static_cast<u32>(whole);
                part[static_cast<std::size_t>(axis)] = clamped - whole;
            }
            if (!is_inside)
                continue;

            Vector3 sum{0.0f, 0.0f, 0.0f};
            f32 weights = 0.0f;
            for (u32 corner = 0; corner < 8; ++corner) {
                const std::array<u32, 3> step{corner & 1, corner >> 1 & 1, corner >> 2 & 1};
                const u32 index = volume.first_probe + low[0] + step[0] +
                                  (low[1] + step[1] + (low[2] + step[2]) * volume.counts[1]) * volume.counts[0];
                const auto& probe = m_probes[index];
                if (!probe.is_active)
                    continue;

                const Vector3 at = grid_place(volume, index) + probe.offset;
                const f32 facing = (at - place).normalized().dot(normal) * 0.5f + 0.5f;
                f32 weight = facing * facing + 0.2f;

                const Vector3 away = biased - at;
                const f32 distance = away.length();
                const auto seen = smooth_texel<DISTANCE_SIDE>(distances_of(index), away / std::max(distance, 1e-5f));
                if (distance > seen.x) {
                    const f32 variance = std::abs(seen.x * seen.x - seen.y);
                    const f32 behind = distance - seen.x;
                    const f32 chance = variance / (variance + behind * behind);
                    weight *= std::max(chance * chance * chance, 0.05f);
                }
                if (weight < 0.2f)
                    weight *= weight * weight / 0.04f;
                for (std::size_t axis = 0; axis < 3; ++axis)
                    weight *= std::max(step[axis] == 1 ? part[axis] : 1.0f - part[axis], 0.001f);

                sum += smooth_texel<IRRADIANCE_SIDE>(irradiance_of(index), normal) * weight;
                weights += weight;
            }
            return weights > 0.0f ? sum / weights : Vector3{0.0f, 0.0f, 0.0f};
        }
        return std::nullopt;
    }

    void LightProbes::trace(const u32 index, const TraceScene& scene, const SkyMap& sky, const u32 seed,
                            Update& update) const {
        const auto& volume = volume_of(index);
        const auto& before = m_probes[index];
        const Vector3 place = grid_place(volume, index) + before.offset;
        const f32 farthest_seen = volume.spacing * 2.6f;
        const f32 room = volume.spacing * 0.15f;
        const f32 largest_offset = volume.spacing * LARGEST_OFFSET;
        const Vector3 inwards = volume.center() - place;

        Dice dice{seed ^ index * 2654435761u};
        const auto turn = random_turn(dice);

        GatheredLight light;
        GatheredDistance distances;
        std::array<Vector3, RAYS> colors;
        std::array<Vector3, RAYS> ways;
        std::size_t lit_rays = 0;
        u32 backs = 0;
        f32 nearest_back = FARTHEST;
        f32 least_effort = FARTHEST;
        f32 nearest_front = FARTHEST;
        Vector3 way_out;
        Vector3 way_near;

        for (u32 ray = 0; ray < RAYS; ++ray) {
            const Vector3 way = turn * spread(ray);
            TraceHit hit;
            f32 distance = FARTHEST;
            std::optional<Vector3> radiance;
            if (!scene.closest(place, way, FARTHEST, hit)) {
                radiance = sky.radiance(way);
            } else if (hit.is_back) {
                ++backs;
                distance = hit.distance * 0.2f;
                const bool leads_inside = way.dot(inwards) > 0.0f && hit.distance + room < largest_offset;
                const f32 effort = leads_inside ? hit.distance : hit.distance + volume.spacing;
                if (effort < least_effort) {
                    least_effort = effort;
                    nearest_back = hit.distance;
                    way_out = way;
                }
            } else {
                distance = hit.distance;
                if (distance < nearest_front) {
                    nearest_front = distance;
                    way_near = way;
                }
                const Vector3 at = place + way * distance + hit.normal * (0.002f + distance * 1e-4f);
                const Vector3 around = irradiance_at(at, hit.normal, -way).value_or(sky.irradiance(hit.normal));
                const Vector3 direct = scene.direct_light(at, hit.normal, dice.roll());
                radiance = hit.object->albedo * (direct + around) +
                           hit.object->emissive * glow_seen(hit.object->radius, distance);
            }

            if (radiance) {
                colors[lit_rays] = *radiance;
                ways[lit_rays++] = way;
            }
            distances.add(way, std::min(distance, farthest_seen));
        }

        tame_rare_rays(std::span{colors}.first(lit_rays));
        for (std::size_t ray = 0; ray < lit_rays; ++ray)
            light.add(ways[ray], colors[ray]);

        update.probe = before;
        update.probe.is_active = static_cast<f32>(backs) < static_cast<f32>(RAYS) * MOST_BACKS;
        update.probe.samples = before.samples + 1;

        Vector3 offset = before.offset;
        if (!update.probe.is_active)
            offset += way_out * (nearest_back + room);
        else if (nearest_front < room)
            offset -= way_near * (room - nearest_front);
        offset = {std::clamp(offset.x, -largest_offset, largest_offset),
                  std::clamp(offset.y, -largest_offset, largest_offset),
                  std::clamp(offset.z, -largest_offset, largest_offset)};
        const bool can_move = before.moves < MOST_MOVES && before.samples < FIRST_BOUNCES;
        if (can_move && (offset - before.offset).length() > volume.spacing * 0.01f) {
            update.probe.offset = offset;
            update.probe.moves = before.moves + 1;
            update.probe.samples = 0;
        }

        const f32 share = share_of_sample(before.samples);
        const auto old_light = irradiance_of(index);
        for (u32 i = 0; i < IRRADIANCE_TEXELS; ++i) {
            const Vector3 sum{light.red[i], light.green[i], light.blue[i]};
            const f32 weight = light.weights[i];
            update.irradiance[i] = weight > 0.0f ? old_light[i] + (sum / weight - old_light[i]) * share : old_light[i];
        }
        const auto old_distances = distances_of(index);
        for (u32 i = 0; i < DISTANCE_TEXELS; ++i) {
            const Vector2 sum{distances.means[i], distances.squares[i]};
            const f32 weight = distances.weights[i];
            update.distances[i] =
                weight > 1e-6f ? old_distances[i] + (sum / weight - old_distances[i]) * share : old_distances[i];
        }
    }

    void LightProbes::store(const u32 index, const Update& update) {
        m_probes[index] = update.probe;
        std::ranges::copy(update.irradiance,
                          m_irradiance.begin() + static_cast<std::ptrdiff_t>(index) * IRRADIANCE_TEXELS);
        std::ranges::copy(update.distances, m_distances.begin() + static_cast<std::ptrdiff_t>(index) * DISTANCE_TEXELS);
    }
} // namespace star::rendering
