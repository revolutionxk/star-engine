#pragma once

#include <array>
#include <vector>

#include "star/rendering/environment_atlas.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    struct ReflectionProbeSnapshot;

    class ReflectionProbePass final : public IRenderPass {
      public:
        ReflectionProbePass(graphics::Device& device, resources::ResourceManager& resources,
                            RenderSystem& render_system, EnvironmentAtlas& atlas);

        [[nodiscard]] std::string_view name() const override {
            return "ReflectionProbes";
        }

        [[nodiscard]] u8 priority() const override {
            return 11;
        }

        void render(const RenderContext& ctx) override;

        [[nodiscard]] Viewport* next_face(const RenderScene& scene);
        void keep_face(const RenderContext& ctx);

      private:
        struct Slot {
            u64 place{0};
            u64 look{0};
            u32 captures{0};
        };

        [[nodiscard]] u64 look_of(const RenderScene& scene) const;
        [[nodiscard]] bool choose_probe(const RenderScene& scene);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;
        EnvironmentAtlas& m_atlas;

        Viewport m_viewport;
        RenderTarget m_panorama;
        std::vector<Slot> m_slots;
        u32 m_seen_atlas{0};

        u32 m_probe{0};
        u32 m_face{0};
        u32 m_rest{0};
        u64 m_look{0};
        bool m_is_capturing{false};

        graphics::UniformId m_post_params;
        graphics::UniformId m_right;
        graphics::UniformId m_up;
        graphics::UniformId m_forward;
        graphics::UniformId m_s_src;
    };
} // namespace star::rendering
