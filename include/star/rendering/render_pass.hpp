#pragma once

#include <string_view>
#include <vector>

#include "star/core/types.hpp"
#include "star/rendering/frame_context.hpp"

namespace star::rendering {
    enum class PassScope : u8 {
        PerView,
        Global
    };

    inline constexpr u8 LAST_SCENE_PRIORITY = 160;
    inline constexpr u8 LAST_PRIORITY = 255;

    class IRenderPass {
      public:
        virtual ~IRenderPass() = default;

        IRenderPass(const IRenderPass&) = delete;
        IRenderPass& operator=(const IRenderPass&) = delete;

        [[nodiscard]] virtual std::string_view name() const = 0;
        [[nodiscard]] virtual u8 priority() const = 0;

        [[nodiscard]] virtual PassScope scope() const {
            return PassScope::PerView;
        }

        [[nodiscard]] virtual std::vector<std::string_view> dependencies() const {
            return {};
        }

        virtual void pre_render(const FrameContext& /*frame*/) {}

        virtual void render(const RenderContext& /*ctx*/) {}

        virtual void post_render(const FrameContext& /*frame*/) {}

        virtual void on_resize(u32 /*width*/, u32 /*height*/) {}

        [[nodiscard]] virtual bool is_enabled() const {
            return true;
        }

      protected:
        IRenderPass() = default;
    };
} // namespace star::rendering
