#pragma once

#include <span>
#include <vector>

#include "star/core/handle.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    struct DeviceCaps;
} // namespace star::graphics

namespace star::rendering {
    struct LightSnapshot;

    struct ShadowTile {
        u32 x{0};
        u32 y{0};
        u32 size{0};
    };

    struct LocalShadow {
        Matrix4 view_proj{Matrix4::identity()};
        ShadowTile tile;
        u32 light{0};
        f32 texel_per_meter{0.0f};
    };

    class ShadowAtlas {
      public:
        void set_sun_size(const u32 size) noexcept {
            m_sun_size = size;
        }

        void plan(std::span<const LightSnapshot> lights, const Vector3& eye, bool homogeneous_depth);

        [[nodiscard]] u32 sun_size() const noexcept {
            return m_sun_size;
        }

        [[nodiscard]] ShadowTile sun_tile(const u32 cascade) const noexcept {
            return {(cascade % 2) * m_sun_size, (cascade / 2) * m_sun_size, m_sun_size};
        }

        [[nodiscard]] u32 width() const noexcept {
            return m_sun_size * 2;
        }

        [[nodiscard]] u32 height() const noexcept {
            return m_locals.empty() ? width() : width() * 2;
        }

        [[nodiscard]] std::span<const LocalShadow> locals() const noexcept {
            return m_locals;
        }

        [[nodiscard]] Matrix4 to_atlas(const Matrix4& view_proj, const ShadowTile& tile,
                                       const graphics::DeviceCaps& caps) const;
        [[nodiscard]] Vector4 inside(const ShadowTile& tile, const graphics::DeviceCaps& caps) const;

      private:
        [[nodiscard]] ShadowTile local_tile(u32 block) const noexcept;
        void add_spot(const LightSnapshot& light, u32 index, u32 block, bool homogeneous_depth);
        void add_point(const LightSnapshot& light, u32 index, u32 block, bool homogeneous_depth);

        u32 m_sun_size{2048};
        std::vector<LocalShadow> m_locals;
    };
} // namespace star::rendering
