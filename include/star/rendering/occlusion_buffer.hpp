#pragma once

#include <array>
#include <span>
#include <vector>

#include "star/core/types.hpp"
#include "star/graphics/vertex.hpp"
#include "star/math/math.hpp"

namespace star::rendering {
    class OcclusionBuffer {
      public:
        static constexpr u32 WIDTH = 256;
        static constexpr u32 HEIGHT = 144;

        void begin(const Matrix4& view_proj, f32 near_plane);
        void draw(std::span<const graphics::Vertex> vertices, std::span<const u32> indices,
                  const std::array<Vector4, 3>& rows, bool is_mirrored, bool is_double_sided);
        void finish();

        [[nodiscard]] bool hides(const AABB& bounds) const;

        [[nodiscard]] std::span<const f32> nearness() const noexcept {
            return m_nearness;
        }

      private:
        static constexpr u32 TILE = 8;
        static constexpr u32 COLUMNS = WIDTH / TILE;
        static constexpr u32 ROWS = HEIGHT / TILE;

        struct Corner {
            f32 x;
            f32 y;
            f32 nearness;
        };

        [[nodiscard]] static Corner on_screen(const Vector3& clip) noexcept;
        void fill(const Corner& a, const Corner& b, const Corner& c, bool is_double_sided);

        std::vector<f32> m_nearness;
        std::array<f32, std::size_t{COLUMNS} * ROWS> m_farthest{};
        std::array<Vector4, 3> m_rows{};
        std::vector<Vector3> m_clip;
        f32 m_near{0.1f};
        bool m_is_empty{true};
    };
} // namespace star::rendering
