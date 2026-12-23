#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "star/core/types.hpp"
#include "star/rendering/frame_context.hpp"
#include "star/rendering/render_graph.hpp"
#include "star/rendering/render_quality.hpp"
#include "star/rendering/render_settings.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/view_allocator.hpp"

namespace star {
    class JobSystem;
} // namespace star

namespace star::graphics {
    class Device;
    class DeviceContext;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class DebugRenderer;
    class ParticleSystem;
    class RenderSystem;
    struct RenderScene;

    class Renderer {
      public:
        Renderer(graphics::Device& device, resources::ResourceManager& resources, JobSystem& jobs);
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        void render(const RenderScene* scene, f32 delta_time);
        void resize(u32 width, u32 height);

        void start_gradually() {
            m_graph.start_gradually();
        }

        [[nodiscard]] bool is_starting() const;
        [[nodiscard]] bool has_settled_light() const noexcept;

        void set_quality(const RenderQuality& quality);

        [[nodiscard]] const RenderQuality& quality() const noexcept {
            return m_quality;
        }

        void add_pass(std::unique_ptr<IRenderPass> pass);
        void remove_pass(std::string_view name);

        template<typename T>
        [[nodiscard]] T* pass() const {
            return m_graph.pass<T>();
        }

        ViewId add_view(const RenderView& view);
        void remove_view(ViewId id);
        [[nodiscard]] RenderView* view(ViewId id);

        [[nodiscard]] DebugRenderer& debug() const noexcept {
            return *m_debug_renderer;
        }

        [[nodiscard]] ParticleSystem& particles() const noexcept {
            return *m_particles;
        }

        [[nodiscard]] DebugRenderer& overlays() const noexcept {
            return *m_overlays;
        }

      private:
        struct ViewEntry {
            ViewId id;
            RenderView view;
        };

        void apply_settings(const RenderSettings& settings);
        void render_views(const FrameContext& frame, graphics::DeviceContext& context);
        void prepare_view(const RenderView& view, const RenderScene* scene) const;
        static void publish_targets(Viewport& viewport);
        void draw_reflections(const FrameContext& frame, graphics::DeviceContext& context);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;

        RenderQuality m_quality;
        PostProcessSettings m_post_settings;
        std::unique_ptr<ViewAllocator> m_view_allocator;
        std::unique_ptr<RenderSystem> m_render_system;
        std::unique_ptr<DebugRenderer> m_debug_renderer;
        std::unique_ptr<DebugRenderer> m_overlays;
        std::unique_ptr<ParticleSystem> m_particles;
        RenderGraph m_graph;

        std::vector<ViewEntry> m_views;
        ViewId m_next_view_id{1};
        u64 m_frame_index{0};
    };
} // namespace star::rendering
