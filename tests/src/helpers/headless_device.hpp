#pragma once

#include <limits>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <bgfx/bgfx.h>
#include <bgfx/platform.h>

#include "star/graphics/buffer.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/graphics/framebuffer.hpp"
#include "star/graphics/shader.hpp"
#include "star/graphics/texture.hpp"
#include "star/math/math.hpp"

namespace test {
    using namespace star;

    class HeadlessBgfx {
      public:
        [[nodiscard]] static bool ready() {
            static const HeadlessBgfx instance;
            return instance.m_ready;
        }

        HeadlessBgfx(const HeadlessBgfx&) = delete;
        HeadlessBgfx& operator=(const HeadlessBgfx&) = delete;

      private:
        HeadlessBgfx() {
            bgfx::renderFrame();
            bgfx::Init init;
            init.type = bgfx::RendererType::Noop;
            m_ready = bgfx::init(init);
        }

        ~HeadlessBgfx() {
            if (m_ready)
                bgfx::shutdown();
        }

        bool m_ready{false};
    };

    class RecordingContext final : public graphics::DeviceContext {
      public:
        explicit RecordingContext(graphics::Device* device) : DeviceContext(device, nullptr) {}

        [[nodiscard]] const std::vector<Matrix4>& matrices(const std::string& uniform) {
            return m_matrices[uniform];
        }

        [[nodiscard]] const std::vector<Vector4>& vectors(const std::string& uniform) {
            return m_vectors[uniform];
        }

        [[nodiscard]] u32 draw_count() const {
            return static_cast<u32>(m_draws.size());
        }

        [[nodiscard]] graphics::ResourceHandle<graphics::Framebuffer> last_drawn_framebuffer() {
            return m_framebuffers[m_draws.back()];
        }

        void limit_draws(const u32 count) {
            m_draw_limit = count;
        }

        void clear_recording() {
            m_matrices.clear();
            m_vectors.clear();
            m_draws.clear();
        }

        graphics::UniformId uniform(const std::string_view name, const graphics::UniformType type, u16) override {
            m_uniforms.push_back({std::string{name}, type});
            return {static_cast<u16>(m_uniforms.size() - 1)};
        }

        void set_uniform(const graphics::UniformId id, const void* data, u16) override {
            const auto& [name, type] = m_uniforms.at(id.index);
            if (type == graphics::UniformType::Mat4)
                m_matrices[name].push_back(*static_cast<const Matrix4*>(data));
            else if (type == graphics::UniformType::Vec4)
                m_vectors[name].push_back(*static_cast<const Vector4*>(data));
        }

        void begin_frame() override {}

        void present() override {}

        void end_frame() override {}

        void resize(u32, u32) override {}

        void touch(u32) override {}

        void set_view_name(u32, std::string_view) override {}

        void set_view_clear(u32, graphics::ClearFlags, u32, f32, u8) override {}

        void set_view_rect(u32, u16, u16, u16, u16) override {}

        void set_view_transform(u32, const Matrix4&, const Matrix4&) override {}

        void set_view_framebuffer(const u32 view_id,
                                  const graphics::ResourceHandle<graphics::Framebuffer> framebuffer) override {
            m_framebuffers[view_id] = framebuffer;
        }

        void set_vertex_buffer(u8, graphics::ResourceHandle<graphics::Buffer>) override {}

        void set_index_buffer(graphics::ResourceHandle<graphics::Buffer>) override {}

        void set_texture(graphics::UniformId, u8, graphics::ResourceHandle<graphics::Texture>) override {}

        void set_transient_vertex_buffer(u8, const void*, u32, graphics::VertexLayoutType) override {}

        void set_transient_index_buffer(const void*, u32, bool) override {}

        void set_transform(const Matrix4&) override {}

        void set_pipeline_state(const graphics::PipelineState&) override {}

        void set_state(u64) override {}

        void blit(u32, graphics::ResourceHandle<graphics::Texture>, u16, u16,
                  graphics::ResourceHandle<graphics::Texture>, u16, u16, u16, u16) override {}

        void collect_view_stats(std::vector<graphics::ViewStats>&) const override {}

        bool has_room_for(graphics::ResourceHandle<graphics::Shader>) override {
            return m_draws.size() < m_draw_limit;
        }

        u32 submit(const u32 view_id, graphics::ResourceHandle<graphics::Shader>) override {
            m_draws.push_back(view_id);
            return 1;
        }

        u32 read_texture(graphics::ResourceHandle<graphics::Texture>, void*) override {
            return 0;
        }

        [[nodiscard]] u32 current_frame() const override {
            return 0;
        }

        [[nodiscard]] graphics::FrameStats frame_stats() const override {
            return {};
        }

      private:
        struct Uniform {
            std::string name;
            graphics::UniformType type;
        };

        std::vector<Uniform> m_uniforms;
        std::map<std::string, std::vector<Matrix4>> m_matrices;
        std::map<std::string, std::vector<Vector4>> m_vectors;
        std::map<u32, graphics::ResourceHandle<graphics::Framebuffer>> m_framebuffers;
        std::vector<u32> m_draws;
        u32 m_draw_limit{std::numeric_limits<u32>::max()};
    };

    class HeadlessDevice final : public graphics::Device {
      public:
        HeadlessDevice() {
            m_context = std::make_shared<RecordingContext>(this);
            m_initialized = true;
        }

        [[nodiscard]] RecordingContext& recording() const {
            return static_cast<RecordingContext&>(*m_context);
        }

        [[nodiscard]] std::string name() const override {
            return "Headless";
        }

        graphics::ResourceHandle<graphics::Buffer> create_buffer(graphics::BufferDescriptor&) override {
            return {m_next_id++, 1};
        }

        struct UploadedTexture {
            u32 width{0};
            u32 height{0};
            u32 mip_levels{0};
            std::vector<u8> bytes;
        };

        [[nodiscard]] const UploadedTexture& last_texture() const {
            return m_last_texture;
        }

        graphics::ResourceHandle<graphics::Texture> create_texture(graphics::TextureDescriptor& desc) override {
            const auto* bytes = static_cast<const u8*>(desc.initial_data);
            m_last_texture = {desc.width, desc.height, desc.mip_levels, {bytes, bytes + desc.size_in_bytes}};
            return {m_next_id++, 1};
        }

        graphics::ResourceHandle<graphics::Texture> create_readback_texture(u16, u16) override {
            return {m_next_id++, 1};
        }

        graphics::ResourceHandle<graphics::Shader> create_shader(graphics::ShaderDescriptor&) override {
            return {m_next_id++, 1};
        }

        graphics::ResourceHandle<graphics::Framebuffer> create_framebuffer(graphics::FramebufferDescriptor&) override {
            return {m_next_id++, 1};
        }

        void destroy_buffer(graphics::ResourceHandle<graphics::Buffer>) override {}

        void destroy_texture(graphics::ResourceHandle<graphics::Texture>) override {}

        void destroy_shader(graphics::ResourceHandle<graphics::Shader>) override {}

        void destroy_framebuffer(graphics::ResourceHandle<graphics::Framebuffer>) override {}

        void set_gpu_profiling(bool) override {}

      private:
        UploadedTexture m_last_texture;
        u32 m_next_id{1};
    };
} // namespace test
