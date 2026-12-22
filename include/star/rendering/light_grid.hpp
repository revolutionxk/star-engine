#pragma once

#include <array>
#include <span>
#include <vector>

#include "star/math/math.hpp"
#include "star/rendering/data_texture.hpp"

namespace star::rendering {
    struct LightBounds {
        Vector3 center;
        f32 radius{0.0f};
    };

    class LightGrid {
      public:
        static constexpr u32 COLUMNS = 16;
        static constexpr u32 ROWS = 9;
        static constexpr u32 SLICES = 24;
        static constexpr u32 CELLS = COLUMNS * ROWS * SLICES;

        explicit LightGrid(graphics::Device& device);

        void build(std::span<const Vector4> table, std::span<const LightBounds> lights, u32 first_light,
                   const Matrix4& view, const Matrix4& projection);

        [[nodiscard]] f32 slices_per_octave() const noexcept {
            return m_slices_per_octave;
        }

        [[nodiscard]] u32 first_grid_texel() const noexcept {
            return m_first_grid_texel;
        }

        [[nodiscard]] Handle<graphics::Texture> texture() const noexcept {
            return m_texture.handle();
        }

      private:
        struct Entry {
            u32 cell;
            u32 light;
        };

        [[nodiscard]] u32 slice_at(f32 depth) const;
        [[nodiscard]] f32 slice_start(u32 slice) const;
        void add(u32 light, const Vector3& center, f32 radius, const Matrix4& projection);

        DataTexture m_texture;
        f32 m_slices_per_octave{1.0f};
        std::vector<Entry> m_entries;
        std::array<u32, CELLS> m_counts{};
        std::vector<Vector4> m_data;
        u32 m_first_grid_texel{0};
    };
} // namespace star::rendering
