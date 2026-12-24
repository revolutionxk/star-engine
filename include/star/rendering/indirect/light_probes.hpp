#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "star/math/math.hpp"

namespace star::rendering {
    class SkyMap;
    class TraceScene;

    struct ProbeVolume {
        Vector3 origin;
        f32 spacing{1.0f};
        std::array<u32, 3> counts{2, 2, 2};
        u32 first_probe{0};
        f32 brightness{1.0f};

        [[nodiscard]] u32 probe_count() const noexcept {
            return counts[0] * counts[1] * counts[2];
        }

        [[nodiscard]] Vector3 center() const noexcept {
            return origin + Vector3{static_cast<f32>(counts[0] - 1), static_cast<f32>(counts[1] - 1),
                                    static_cast<f32>(counts[2] - 1)} *
                                (spacing * 0.5f);
        }

        bool operator==(const ProbeVolume&) const = default;
    };

    struct Disturbance {
        struct Place {
            Vector3 center;
            f32 radius{0.0f};
        };

        std::vector<Place> places;
        bool is_everywhere{false};
        bool has_new_shapes{false};
    };

    class LightProbes {
      public:
        static constexpr u32 IRRADIANCE_SIDE = 6;
        static constexpr u32 DISTANCE_SIDE = 14;
        static constexpr u32 IRRADIANCE_TEXELS = IRRADIANCE_SIDE * IRRADIANCE_SIDE;
        static constexpr u32 DISTANCE_TEXELS = DISTANCE_SIDE * DISTANCE_SIDE;
        static constexpr u32 SETTLED = 36;

        struct Probe {
            Vector3 offset;
            u32 samples{0};
            u32 moves{0};
            bool is_active{false};
        };

        struct Update {
            Probe probe;
            std::array<Vector3, IRRADIANCE_TEXELS> irradiance;
            std::array<Vector2, DISTANCE_TEXELS> distances;
            bool is_traced{false};
        };

        [[nodiscard]] bool is_settled() const;
        [[nodiscard]] bool is_settled(u32 first, u32 count) const;
        [[nodiscard]] f32 readiness() const;
        [[nodiscard]] f32 distance_to(const Vector3& place, u32 first, u32 count) const;

        void reset(std::vector<ProbeVolume> volumes);
        void doubt(const Disturbance& disturbance);

        [[nodiscard]] u32 count() const noexcept {
            return static_cast<u32>(m_probes.size());
        }

        [[nodiscard]] const std::vector<ProbeVolume>& volumes() const noexcept {
            return m_volumes;
        }

        [[nodiscard]] const Probe& operator[](const u32 index) const {
            return m_probes[index];
        }

        [[nodiscard]] std::span<const Vector3> irradiance_of(u32 probe) const;
        [[nodiscard]] std::span<const Vector2> distances_of(u32 probe) const;

        void trace(u32 probe, const TraceScene& scene, const SkyMap& sky, u32 seed, Update& update) const;
        void store(u32 probe, const Update& update);

      private:
        [[nodiscard]] const ProbeVolume& volume_of(u32 probe) const;
        [[nodiscard]] Vector3 grid_place(const ProbeVolume& volume, u32 probe) const;
        [[nodiscard]] std::optional<Vector3> irradiance_at(const Vector3& place, const Vector3& normal,
                                                           const Vector3& to_eye) const;

        std::vector<ProbeVolume> m_volumes;
        std::vector<Probe> m_probes;
        std::vector<Vector3> m_irradiance;
        std::vector<Vector2> m_distances;
    };
} // namespace star::rendering
