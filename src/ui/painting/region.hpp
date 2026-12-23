#pragma once

#include <algorithm>

namespace star::ui {
    struct Region {
        int left{0};
        int top{0};
        int right{0};
        int bottom{0};

        bool operator==(const Region&) const = default;

        [[nodiscard]] int width() const noexcept {
            return right - left;
        }

        [[nodiscard]] int height() const noexcept {
            return bottom - top;
        }

        [[nodiscard]] bool is_empty() const noexcept {
            return right <= left || bottom <= top;
        }

        [[nodiscard]] Region within(const Region& other) const noexcept {
            return {std::max(left, other.left), std::max(top, other.top), std::min(right, other.right),
                    std::min(bottom, other.bottom)};
        }

        [[nodiscard]] bool touches(const Region& other) const noexcept {
            return !within(other).is_empty();
        }

        [[nodiscard]] Region joined(const Region& other) const noexcept {
            if (is_empty())
                return other;
            if (other.is_empty())
                return *this;
            return {std::min(left, other.left), std::min(top, other.top), std::max(right, other.right),
                    std::max(bottom, other.bottom)};
        }

        [[nodiscard]] Region moved(const int x, const int y) const noexcept {
            return {left + x, top + y, right + x, bottom + y};
        }

        [[nodiscard]] Region grown(const int by) const noexcept {
            return {left - by, top - by, right + by, bottom + by};
        }

        [[nodiscard]] Region aligned(const int step) const noexcept {
            const auto down = [step](const int value) { return (value >= 0 ? value : value - step + 1) / step * step; };
            const auto up = [&down, step](const int value) { return down(value + step - 1); };
            return {down(left), down(top), up(right), up(bottom)};
        }
    };
} // namespace star::ui
