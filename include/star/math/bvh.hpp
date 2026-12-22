#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <span>
#include <vector>

#include "aabb.hpp"
#include "ray.hpp"

namespace star::math {
    class Bvh {
      public:
        Bvh() = default;

        explicit Bvh(const std::span<const AABB> boxes) : m_order(boxes.size()) {
            std::iota(m_order.begin(), m_order.end(), 0u);
            if (!boxes.empty())
                build(boxes);
        }

        [[nodiscard]] const std::vector<u32>& order() const noexcept {
            return m_order;
        }

        [[nodiscard]] bool is_empty() const noexcept {
            return m_nodes.empty();
        }

        struct Part {
            u32 root{0};
            AABB box;
        };

        [[nodiscard]] std::vector<Part> parts(const std::size_t wanted) const {
            const auto part_of = [this](const u32 node) { return Part{node, {m_nodes[node].min, m_nodes[node].max}}; };
            const auto by_size = [](const Part& part) { return half_area(part.box); };
            std::vector<Part> opened;
            std::vector<Part> closed;
            if (!m_nodes.empty())
                opened.push_back(part_of(0));
            while (!opened.empty() && opened.size() + closed.size() < wanted) {
                std::ranges::pop_heap(opened, {}, by_size);
                const Part largest = opened.back();
                opened.pop_back();
                const Node& node = m_nodes[largest.root];
                if (node.count > 0) {
                    closed.push_back(largest);
                    continue;
                }
                for (const u32 child : {node.first, node.first + 1}) {
                    opened.push_back(part_of(child));
                    std::ranges::push_heap(opened, {}, by_size);
                }
            }
            closed.insert(closed.end(), opened.begin(), opened.end());
            return closed;
        }

        template<typename Visitor>
        void walk(const Vector3T<f32>& origin, const Vector3T<f32>& direction, f32& reach, const Visitor& visit,
                  const u32 root = 0) const {
            if (m_nodes.empty())
                return;

            const auto inverted = [](const f32 value) {
                return 1.0f / (std::abs(value) > 1e-20f ? value : std::copysign(1e-20f, value));
            };
            const Vector3T<f32> inverse{inverted(direction.x), inverted(direction.y), inverted(direction.z)};
            const auto entry_of = [&](const Node& node) {
                const f32 x0 = (node.min.x - origin.x) * inverse.x;
                const f32 x1 = (node.max.x - origin.x) * inverse.x;
                const f32 y0 = (node.min.y - origin.y) * inverse.y;
                const f32 y1 = (node.max.y - origin.y) * inverse.y;
                const f32 z0 = (node.min.z - origin.z) * inverse.z;
                const f32 z1 = (node.max.z - origin.z) * inverse.z;
                const f32 entry = std::max({std::min(x0, x1), std::min(y0, y1), std::min(z0, z1), 0.0f});
                const f32 exit = std::min({std::max(x0, x1), std::max(y0, y1), std::max(z0, z1), reach});
                return entry <= exit ? entry : NEVER;
            };

            struct Pending {
                u32 node;
                f32 entry;
            };

            std::array<Pending, DEEPEST> waiting;
            u32 count = 0;
            if (const f32 entry = entry_of(m_nodes[root]); entry != NEVER)
                waiting[count++] = {root, entry};

            while (count > 0) {
                const auto [index, entry] = waiting[--count];
                if (entry > reach)
                    continue;
                const Node& node = m_nodes[index];
                if (node.count > 0) {
                    for (u32 slot = node.first; slot < node.first + node.count; ++slot)
                        if (visit(slot, reach))
                            return;
                    continue;
                }
                Pending near{node.first, entry_of(m_nodes[node.first])};
                Pending far{node.first + 1, entry_of(m_nodes[node.first + 1])};
                if (near.entry > far.entry)
                    std::swap(near, far);
                if (far.entry != NEVER && count < DEEPEST)
                    waiting[count++] = far;
                if (near.entry != NEVER && count < DEEPEST)
                    waiting[count++] = near;
            }
        }

      private:
        struct Node {
            Vector3T<f32> min;
            u32 first{0};
            Vector3T<f32> max;
            u32 count{0};
        };

        struct Split {
            int axis{-1};
            f32 place{0.0f};
        };

        static constexpr f32 NEVER = std::numeric_limits<f32>::infinity();
        static constexpr u32 DEEPEST = 96;
        static constexpr u32 LEAF_SIZE = 4;
        static constexpr u32 BINS = 12;

        static f32 half_area(const AABB& box) {
            if (!box.is_valid())
                return 0.0f;
            const auto size = box.extents();
            return size.x * size.y + size.y * size.z + size.z * size.x;
        }

        [[nodiscard]] Split best_split(const std::span<const AABB> boxes, const u32 first, const u32 count,
                                       const AABB& centers) const {
            Split best;
            f32 best_cost = NEVER;
            for (int axis = 0; axis < 3; ++axis) {
                const f32 start = centers.min[axis];
                const f32 length = centers.max[axis] - start;
                if (length <= 1e-7f)
                    continue;

                std::array<AABB, BINS> bins{};
                std::array<u32, BINS> counts{};
                for (u32 i = first; i < first + count; ++i) {
                    const auto& box = boxes[m_order[i]];
                    const f32 place = (box.center()[axis] - start) / length * static_cast<f32>(BINS);
                    const u32 bin = std::min(static_cast<u32>(place), BINS - 1);
                    bins[bin].expand(box);
                    ++counts[bin];
                }

                std::array<f32, BINS> right_cost{};
                AABB right;
                u32 right_count = 0;
                for (u32 bin = BINS - 1; bin > 0; --bin) {
                    right.expand(bins[bin]);
                    right_count += counts[bin];
                    right_cost[bin] = half_area(right) * static_cast<f32>(right_count);
                }
                AABB left;
                u32 left_count = 0;
                for (u32 bin = 1; bin < BINS; ++bin) {
                    left.expand(bins[bin - 1]);
                    left_count += counts[bin - 1];
                    if (left_count == 0 || left_count == count)
                        continue;
                    const f32 cost = half_area(left) * static_cast<f32>(left_count) + right_cost[bin];
                    if (cost < best_cost) {
                        best_cost = cost;
                        best = {axis, start + length * static_cast<f32>(bin) / static_cast<f32>(BINS)};
                    }
                }
            }
            return best;
        }

        void build(const std::span<const AABB> boxes) {
            struct Task {
                u32 node;
                u32 first;
                u32 count;
            };

            m_nodes.reserve(boxes.size());
            m_nodes.emplace_back();
            std::vector<Task> tasks{{0, 0, static_cast<u32>(boxes.size())}};
            while (!tasks.empty()) {
                const auto [index, first, count] = tasks.back();
                tasks.pop_back();

                AABB bounds;
                AABB centers;
                for (u32 i = first; i < first + count; ++i) {
                    bounds.expand(boxes[m_order[i]]);
                    centers.expand(boxes[m_order[i]].center());
                }
                m_nodes[index].min = bounds.min;
                m_nodes[index].max = bounds.max;

                const Split split = count > LEAF_SIZE ? best_split(boxes, first, count, centers) : Split{};
                u32 middle = first;
                if (split.axis >= 0) {
                    const auto begin = m_order.begin() + first;
                    middle = first + static_cast<u32>(std::partition(begin, begin + count,
                                                                     [&](const u32 item) {
                                                                         return boxes[item].center()[split.axis] <
                                                                                split.place;
                                                                     }) -
                                                      begin);
                }
                if (middle == first || middle == first + count) {
                    m_nodes[index].first = first;
                    m_nodes[index].count = count;
                    continue;
                }

                const auto children = static_cast<u32>(m_nodes.size());
                m_nodes.emplace_back();
                m_nodes.emplace_back();
                m_nodes[index].first = children;
                m_nodes[index].count = 0;
                tasks.push_back({children, first, middle - first});
                tasks.push_back({children + 1, middle, first + count - middle});
            }
        }

        std::vector<Node> m_nodes;
        std::vector<u32> m_order;
    };
} // namespace star::math
