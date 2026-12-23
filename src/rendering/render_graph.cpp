#include "star/rendering/render_graph.hpp"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "star/core/common.hpp"
#include "star/core/logger.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/renderer.hpp"

namespace star::rendering {
    constexpr f32 QUICK_FRAME = 0.03f;

    RenderGraph::RenderGraph() = default;
    RenderGraph::~RenderGraph() = default;

    void RenderGraph::add_pass(std::unique_ptr<IRenderPass> pass) {
        if (!pass) {
            STAR_LOG_WARN(LogCategory::Rendering, "RenderGraph: rejected null pass");
            return;
        }

        STAR_LOG_INFO(LogCategory::Rendering, "RenderGraph: adding pass '{}' (priority {})", pass->name(),
                      pass->priority());

        m_passes.push_back(std::move(pass));
        m_dirty = true;
    }

    void RenderGraph::remove_pass(std::string_view name) {
        const auto erased =
            std::erase_if(m_passes, [name](const std::unique_ptr<IRenderPass>& pass) { return pass->name() == name; });

        if (erased > 0) {
            STAR_LOG_INFO(LogCategory::Rendering, "RenderGraph: removed pass '{}'", name);
            m_dirty = true;
        } else {
            STAR_LOG_WARN(LogCategory::Rendering, "RenderGraph: pass '{}' not found", name);
        }
    }

    void RenderGraph::compile() {
        if (!m_dirty) {
            return;
        }

        m_ordered.clear();
        m_ordered.reserve(m_passes.size());

        std::unordered_map<std::string_view, std::size_t> name_to_index;
        name_to_index.reserve(m_passes.size());
        for (std::size_t i = 0; i < m_passes.size(); ++i) {
            name_to_index.emplace(m_passes[i]->name(), i);
        }

        std::vector<std::vector<std::size_t>> adj(m_passes.size());
        std::vector<u32> in_degree(m_passes.size(), 0);

        for (std::size_t i = 0; i < m_passes.size(); ++i) {
            for (const auto dep_name : m_passes[i]->dependencies()) {
                const auto it = name_to_index.find(dep_name);
                if (it == name_to_index.end()) {
                    STAR_LOG_WARN(LogCategory::Rendering,
                                  "RenderGraph: pass '{}' depends on missing pass '{}', edge ignored",
                                  m_passes[i]->name(), dep_name);
                    continue;
                }
                adj[it->second].push_back(i);
                ++in_degree[i];
            }
        }

        const auto priority_cmp = [this](const std::size_t a, const std::size_t b) {
            const u8 pa = m_passes[a]->priority();
            const u8 pb = m_passes[b]->priority();
            if (pa != pb) {
                return pa > pb;
            }
            return a > b;
        };

        std::vector<std::size_t> ready;
        ready.reserve(m_passes.size());
        for (std::size_t i = 0; i < m_passes.size(); ++i) {
            if (in_degree[i] == 0) {
                ready.push_back(i);
            }
        }
        std::ranges::make_heap(ready, priority_cmp);

        while (!ready.empty()) {
            std::ranges::pop_heap(ready, priority_cmp);
            const std::size_t idx = ready.back();
            ready.pop_back();

            m_ordered.push_back(m_passes[idx].get());

            for (const std::size_t next : adj[idx]) {
                if (--in_degree[next] == 0) {
                    ready.push_back(next);
                    std::ranges::push_heap(ready, priority_cmp);
                }
            }
        }

        if (m_ordered.size() != m_passes.size()) {
            STAR_LOG_ERROR(LogCategory::Rendering,
                           "RenderGraph: dependency cycle detected ({} of {} passes scheduled), falling back to "
                           "priority-only order",
                           m_ordered.size(), m_passes.size());

            m_ordered.clear();
            for (const auto& pass : m_passes) {
                m_ordered.push_back(pass.get());
            }
            std::ranges::sort(m_ordered,
                              [](const IRenderPass* a, const IRenderPass* b) { return a->priority() < b->priority(); });
        }

        STAR_LOG_DEBUG(LogCategory::Rendering, "RenderGraph: compiled {} passes", m_ordered.size());
        for (const auto* pass : m_ordered) {
            STAR_LOG_DEBUG(LogCategory::Rendering, "  - {} (priority {})", pass->name(), pass->priority());
        }

        m_dirty = false;
    }

    void RenderGraph::start_gradually() {
        compile();
        m_starts = 0;
        m_waiting.clear();
        for (const auto* pass : m_ordered)
            if (pass->scope() == PassScope::PerView)
                m_waiting.insert(pass);
    }

    bool RenderGraph::is_starting() const {
        return std::ranges::any_of(m_waiting, &IRenderPass::is_enabled);
    }

    void RenderGraph::pre_render(const FrameContext& frame) {
        compile();
        const bool can_hurry = m_starts_left == 0 && frame.delta_time < QUICK_FRAME;
        m_starts = can_hurry ? m_starts + 1 : 1;
        m_starts_left = m_starts;
        for (auto* pass : m_ordered) {
            if (pass->is_enabled()) {
                pass->pre_render(frame);
            }
        }
    }

    void RenderGraph::execute(const PassScope scope, const FrameContext& frame, graphics::DeviceContext& context,
                              const u8 last_priority) {
        compile();
        for (auto* pass : m_ordered) {
            if (!pass->is_enabled() || pass->scope() != scope || pass->priority() > last_priority)
                continue;
            if (m_waiting.contains(pass)) {
                if (m_starts_left == 0)
                    return;
                --m_starts_left;
                m_waiting.erase(pass);
            }
            const RenderContext ctx{frame, context, frame.views.acquire(pass->name())};
            pass->render(ctx);
        }
    }

    void RenderGraph::post_render(const FrameContext& frame) {
        for (auto* pass : m_ordered) {
            if (pass->is_enabled()) {
                pass->post_render(frame);
            }
        }
    }

    void RenderGraph::resize(const u32 width, const u32 height) {
        compile();
        for (auto* pass : m_ordered) {
            pass->on_resize(width, height);
        }
    }

} // namespace star::rendering
