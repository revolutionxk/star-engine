#pragma once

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

        HeadlessBgfx(const HeadlessBgfx&) = delete;
        HeadlessBgfx& operator=(const HeadlessBgfx&) = delete;

        [[nodiscard]] bool ready() const noexcept {
            return m_ready;
        }

      private:
        bool m_ready{false};
    };

    class RecordingContext final : public graphics::DeviceContext {
      public:
        explicit RecordingContext(graphics::Device* device) : DeviceContext(device, nullptr) {}

        [[nodiscard]] const std::vector<Matrix4>& matrices(const std::string& uniform) {
            return m_matrices[uniform];
        }

        void clear_recording() {
            m_matrices.clear();
        }

        graphics::UniformId uniform(const std::string_view name, const graphics::UniformType type, u16) override {
            m_uniforms.push_back({std::string{name}, type});
            return {static_cast<u16>(m_uniforms.size() - 1)};
        }

        void set_uniform(const graphics::UniformId id, const void* data, u16) override {
            if (const auto& [name, type] = m_uniforms.at(id.index); type == graphics::UniformType::Mat4)
                m_matrices[name].push_back(*static_cast<const Matrix4*>(data));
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

        void set_view_framebuffer(u32, graphics::ResourceHandle<graphics::Framebuffer>) override {}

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

        u32 submit(u32, graphics::ResourceHandle<graphics::Shader>) override {
            return 0;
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

        graphics::ResourceHandle<graphics::Texture> create_texture(graphics::TextureDescriptor&) override {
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
        u32 m_next_id{1};
    };
} // namespace test
