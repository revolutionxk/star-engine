#pragma once

#include <functional>
#include <utility>

#include "star/rendering/render_pass.hpp"

namespace star::editor {
    class StudioPass final : public rendering::IRenderPass {
      public:
        using Draw = std::function<void(const rendering::RenderContext&)>;

        explicit StudioPass(Draw draw) : m_draw(std::move(draw)) {}

        [[nodiscard]] std::string_view name() const override {
            return "Studio";
        }

        [[nodiscard]] u8 priority() const override {
            return 230;
        }

        [[nodiscard]] rendering::PassScope scope() const override {
            return rendering::PassScope::Global;
        }

        void render(const rendering::RenderContext& ctx) override {
            m_draw(ctx);
        }

      private:
        Draw m_draw;
    };
} // namespace star::editor
