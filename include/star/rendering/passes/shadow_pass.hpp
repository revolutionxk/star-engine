#pragma once

#include <array>

#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/shadow_settings.hpp"

namespace star::rendering {
    class ShadowPass final : public IRenderPass {
      public:
        ShadowPass(graphics::Device& device, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "ShadowPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 50;
        }

        void render(const RenderContext& ctx) override;

        void set_settings(const ShadowSettings& settings) noexcept {
            m_settings = settings;
        }

      private:
        [[nodiscard]] u32 active_cascade_count() const;
        void compute_splits(f32 near_plane, f32 far_plane, std::array<f32, MAX_SHADOW_CASCADES + 1>& out) const;
        [[nodiscard]] RenderSystem::CascadeState fit_cascade(const Viewport& viewport, const Vector3& light_dir,
                                                             f32 split_near, f32 split_far) const;

        void bind_tile(graphics::DeviceContext& gpu, u32 view, const ShadowTile& tile) const;
        void draw_locals(const RenderContext& ctx);

        graphics::Device& m_device;
        RenderSystem& m_render_system;

        RenderTarget m_target;
        ShadowSettings m_settings;
        u64 m_locals_drawn_in{0};
    };
} // namespace star::rendering
