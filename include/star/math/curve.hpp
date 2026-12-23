#pragma once

#include <algorithm>
#include <vector>

#include "star/math/vector4.hpp"

namespace star::math {
    struct Curve {
        struct Key {
            f32 time{0.0f};
            f32 value{0.0f};

            [[nodiscard]] bool operator==(const Key&) const = default;
        };

        std::vector<Key> keys{{0.0f, 1.0f}, {1.0f, 1.0f}};

        [[nodiscard]] f32 at(const f32 time) const {
            if (keys.empty())
                return 0.0f;
            const auto after = std::ranges::upper_bound(keys, time, {}, &Key::time);
            if (after == keys.begin())
                return keys.front().value;
            if (after == keys.end())
                return keys.back().value;
            const auto index = static_cast<std::size_t>(after - keys.begin()) - 1;
            const auto& [from, low] = keys[index];
            const auto& [to, high] = keys[index + 1];
            const f32 span = to - from;
            const f32 t = (time - from) / span;
            const f32 t2 = t * t;
            const f32 t3 = t2 * t;
            return (2.0f * t3 - 3.0f * t2 + 1.0f) * low + (t3 - 2.0f * t2 + t) * span * slope_at(index) +
                   (3.0f * t2 - 2.0f * t3) * high + (t3 - t2) * span * slope_at(index + 1);
        }

        [[nodiscard]] bool operator==(const Curve&) const = default;

      private:
        [[nodiscard]] f32 slope_after(const std::size_t index) const {
            return (keys[index + 1].value - keys[index].value) /
                   std::max(keys[index + 1].time - keys[index].time, 1e-5f);
        }

        [[nodiscard]] f32 slope_at(const std::size_t index) const {
            if (index == 0)
                return slope_after(0);
            if (index + 1 == keys.size())
                return slope_after(index - 1);
            const f32 before = slope_after(index - 1);
            const f32 after = slope_after(index);
            return before * after > 0.0f ? 2.0f * before * after / (before + after) : 0.0f;
        }
    };

    struct Gradient {
        struct Stop {
            f32 time{0.0f};
            Vector4T<f32> color{1.0f, 1.0f, 1.0f, 1.0f};

            [[nodiscard]] bool operator==(const Stop&) const = default;
        };

        std::vector<Stop> stops{{0.0f}, {1.0f}};

        [[nodiscard]] Vector4T<f32> at(const f32 time) const {
            if (stops.empty())
                return {1.0f, 1.0f, 1.0f, 1.0f};
            const auto after = std::ranges::upper_bound(stops, time, {}, &Stop::time);
            if (after == stops.begin())
                return stops.front().color;
            if (after == stops.end())
                return stops.back().color;
            const auto before = after - 1;
            const f32 t = (time - before->time) / std::max(after->time - before->time, 1e-5f);
            return before->color * (1.0f - t) + after->color * t;
        }

        [[nodiscard]] bool operator==(const Gradient&) const = default;
    };
} // namespace star::math
