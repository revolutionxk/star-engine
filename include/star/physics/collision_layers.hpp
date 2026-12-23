#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "star/core/types.hpp"

namespace star::physics {
    using LayerMask = u32;

    inline constexpr std::size_t MOST_LAYERS = 32;
    inline constexpr LayerMask ALL_LAYERS = ~LayerMask{0};
    inline constexpr u8 DEFAULT_LAYER = 0;

    class CollisionLayers {
      public:
        CollisionLayers();

        [[nodiscard]] static CollisionLayers read(const nlohmann::json& document);
        [[nodiscard]] nlohmann::json write() const;

        [[nodiscard]] const std::vector<std::string>& names() const noexcept {
            return m_names;
        }

        [[nodiscard]] bool is_used(std::size_t layer) const noexcept;
        [[nodiscard]] int find(std::string_view name) const noexcept;

        bool add(std::string name);
        void rename(std::size_t layer, std::string name);
        void remove(std::size_t layer);

        void set_colliding(std::size_t first, std::size_t second, bool is_colliding) noexcept;

        [[nodiscard]] LayerMask colliding_with(const std::size_t layer) const noexcept {
            return layer < MOST_LAYERS ? m_masks[layer] : ALL_LAYERS;
        }

        [[nodiscard]] bool are_colliding(const std::size_t first, const std::size_t second) const noexcept {
            return (colliding_with(first) >> second & 1) != 0;
        }

        [[nodiscard]] bool operator==(const CollisionLayers&) const = default;

      private:
        std::vector<std::string> m_names{"Default"};
        std::array<LayerMask, MOST_LAYERS> m_masks{};
    };
} // namespace star::physics
