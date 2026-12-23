#pragma once

#include <memory>
#include <string_view>
#include <typeinfo>
#include <unordered_set>
#include <vector>

#include "star/core/types.hpp"
#include "star/rendering/render_pass.hpp"

namespace star::graphics {
    class Device;
    class DeviceContext;
} // namespace star::graphics

namespace star::rendering {
    class RenderGraph {
      public:
        RenderGraph();
        ~RenderGraph();

        RenderGraph(const RenderGraph&) = delete;
        RenderGraph& operator=(const RenderGraph&) = delete;

        void add_pass(std::unique_ptr<IRenderPass> pass);
        void remove_pass(std::string_view name);

        template<typename T>
        [[nodiscard]] T* pass() const {
            for (const auto& pass : m_passes)
                if (IRenderPass& candidate = *pass; typeid(candidate) == typeid(T))
                    return static_cast<T*>(&candidate);
            return nullptr;
        }

        void pre_render(const FrameContext& frame);
        void execute(PassScope scope, const FrameContext& frame, graphics::DeviceContext& context,
                     u8 last_priority = LAST_PRIORITY);
        void post_render(const FrameContext& frame);

        void resize(u32 width, u32 height);

        void start_gradually();
        [[nodiscard]] bool is_starting() const;

      private:
        void compile();

        std::vector<std::unique_ptr<IRenderPass>> m_passes;
        std::vector<IRenderPass*> m_ordered;
        std::unordered_set<const IRenderPass*> m_waiting;
        u32 m_starts{0};
        u32 m_starts_left{0};
        bool m_dirty{true};
    };
} // namespace star::rendering
