#pragma once

#include "star/rendering/render_pass.hpp"

namespace star::rendering {
    class RenderSystem;

    class GeometryPass final : public IRenderPass {
      public:
        explicit GeometryPass(RenderSystem& render_system) : m_render_system(render_system) {}

        [[nodiscard]] std::string_view name() const override {
            return "Geometry";
        }

        [[nodiscard]] u8 priority() const override {
            return 60;
        }

        void render(const RenderContext& ctx) override;

      private:
        RenderSystem& m_render_system;
    };

    class OpaquePass final : public IRenderPass {
      public:
        explicit OpaquePass(RenderSystem& render_system) : m_render_system(render_system) {}

        [[nodiscard]] std::string_view name() const override {
            return "Opaque";
        }

        [[nodiscard]] u8 priority() const override {
            return 100;
        }

        void render(const RenderContext& ctx) override;

      private:
        RenderSystem& m_render_system;
    };

    class TransparentPass final : public IRenderPass {
      public:
        explicit TransparentPass(RenderSystem& render_system) : m_render_system(render_system) {}

        [[nodiscard]] std::string_view name() const override {
            return "Transparent";
        }

        [[nodiscard]] u8 priority() const override {
            return LAST_SCENE_PRIORITY;
        }

        void render(const RenderContext& ctx) override;

      private:
        RenderSystem& m_render_system;
    };

    class EdgesPass final : public IRenderPass {
      public:
        explicit EdgesPass(RenderSystem& render_system) : m_render_system(render_system) {}

        [[nodiscard]] std::string_view name() const override {
            return "Edges";
        }

        [[nodiscard]] u8 priority() const override {
            return LAST_SCENE_PRIORITY + 5;
        }

        void render(const RenderContext& ctx) override;

      private:
        RenderSystem& m_render_system;
    };
} // namespace star::rendering
