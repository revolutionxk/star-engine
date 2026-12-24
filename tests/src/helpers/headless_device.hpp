#pragma once

#include <limits>
#include <map>
#include <memory>
#include <span>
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

        [[nodiscard]] Handle<graphics::Framebuffer> last_drawn_framebuffer() {
            return m_framebuffers[m_draws.back()];
        }

        void limit_draws(const u32 count) {
            m_draw_limit = count;
        }

        void clear_recording() {
            m_matrices.clear();
            m_vectors.clear();
            m_draws.clear();
            m_instance_count = 0;
        }

        graphics::UniformId uniform(const std::string_view name, const graphics::UniformType type, u16,
                                    graphics::UniformRate) override {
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

        void set_view_uniform(u32, const graphics::UniformId id, const void* data, const u16 count) override {
            set_uniform(id, data, count);
        }

        void end_frame() override {}

        void draw_to(void*) override {}

        void resize(u32, u32) override {}

        void set_vsync(bool) override {}

        void touch(u32) override {}

        void set_view_name(u32, std::string_view) override {}

        void set_view_clear(u32, graphics::ClearFlags, u32, f32, u8) override {}

        void set_view_rect(u32, u16, u16, u16, u16) override {}

        void set_view_transform(u32, const Matrix4&, const Matrix4&) override {}

        void reset_view(u32) override {}

        void keep_draw_order(u32, bool) override {}

        void set_view_framebuffer(const u32 view_id, const Handle<graphics::Framebuffer> framebuffer) override {
            m_framebuffers[view_id] = framebuffer;
        }

        void divert(Handle<graphics::Framebuffer>, Handle<graphics::Framebuffer>) override {}

        std::optional<u32> upload_geometry(const void*, u32, graphics::VertexLayoutType,
                                           std::span<const u32>) override {
            return 0;
        }

        void set_uploaded_geometry(u32, u32, u32) override {}

        void set_vertex_buffer(u8, Handle<graphics::Buffer>) override {}

        void set_index_buffer(Handle<graphics::Buffer>) override {}

        void set_index_range(Handle<graphics::Buffer>, u32, u32) override {}

        bool set_instances(const std::span<const Vector4> data, const u32 vectors_each) override {
            m_instance_count += static_cast<u32>(data.size()) / vectors_each;
            return true;
        }

        [[nodiscard]] u32 instance_count() const {
            return m_instance_count;
        }

        void set_texture(graphics::UniformId, u8, Handle<graphics::Texture>, graphics::Sampling) override {}

        void set_image(u8, Handle<graphics::Texture>, graphics::ImageAccess, graphics::TextureFormat) override {}

        void update_texture(Handle<graphics::Texture>, u32, u32, const void*, std::size_t, u32) override {}

        void set_transient_vertex_buffer(u8, const void*, u32, graphics::VertexLayoutType) override {}

        void set_transient_index_buffer(const void*, u32, bool) override {}

        void set_transform(const Matrix4&) override {}

        void set_pipeline_state(const graphics::PipelineState& state) override {
            m_state = state;
        }

        void set_scissor(const u16 x, const u16 y, const u16 width, const u16 height) override {
            m_scissors.push_back(
                {static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(width), static_cast<f32>(height)});
        }

        [[nodiscard]] const std::vector<Vector4>& scissors() const {
            return m_scissors;
        }

        [[nodiscard]] const graphics::PipelineState& last_state() const {
            return m_state;
        }

        void blit(u32, Handle<graphics::Texture>, u16, u16, Handle<graphics::Texture>, u16, u16, u16, u16) override {}

        void collect_view_stats(std::vector<graphics::ViewStats>&) const override {}

        bool has_room_for(Handle<graphics::Shader>) override {
            return m_draws.size() < m_draw_limit;
        }

        u32 submit(const u32 view_id, Handle<graphics::Shader>) override {
            m_draws.push_back(view_id);
            return 1;
        }

        void dispatch(u32, Handle<graphics::Shader>, u32, u32, u32) override {}

        u32 read_texture(Handle<graphics::Texture>, void*) override {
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
        std::map<u32, Handle<graphics::Framebuffer>> m_framebuffers;
        std::vector<u32> m_draws;
        std::vector<Vector4> m_scissors;
        graphics::PipelineState m_state;
        u32 m_draw_limit{std::numeric_limits<u32>::max()};
        u32 m_instance_count{0};
    };

    class HeadlessDevice final : public graphics::Device {
      public:
        HeadlessDevice() {
            m_context = std::make_unique<RecordingContext>(this);
            m_initialized = true;
        }

        [[nodiscard]] RecordingContext& recording() const {
            return static_cast<RecordingContext&>(*m_context);
        }

        [[nodiscard]] std::string name() const override {
            return "Headless";
        }

        Handle<graphics::Buffer> create_buffer(const graphics::BufferDescriptor&) override {
            return {m_next_id++, 1};
        }

        struct UploadedTexture {
            u32 width{0};
            u32 height{0};
            u32 mip_levels{0};
            std::vector<u8> bytes;
        };

        [[nodiscard]] const std::vector<UploadedTexture>& uploaded_textures() const {
            return m_uploaded_textures;
        }

        [[nodiscard]] const UploadedTexture& last_texture() const {
            return m_uploaded_textures.back();
        }

        Handle<graphics::Texture> create_texture(const graphics::TextureDescriptor& descriptor) override {
            const auto* bytes = static_cast<const u8*>(descriptor.initial_data);
            if (descriptor.initial_data)
                m_uploaded_textures.push_back({descriptor.width,
                                               descriptor.height,
                                               descriptor.mip_levels,
                                               {bytes, bytes + descriptor.size_in_bytes}});
            return {m_next_id++, 1};
        }

        Handle<graphics::Texture> create_readback_texture(u16, u16, graphics::TextureFormat) override {
            return {m_next_id++, 1};
        }

        Handle<graphics::Shader> create_shader(const graphics::ShaderDescriptor&) override {
            return {m_next_id++, 1};
        }

        Handle<graphics::Framebuffer> create_framebuffer(const graphics::FramebufferDescriptor&) override {
            return {m_next_id++, 1};
        }

        void destroy_buffer(Handle<graphics::Buffer>) override {}

        void destroy_texture(Handle<graphics::Texture>) override {}

        void destroy_shader(Handle<graphics::Shader>) override {}

        void destroy_framebuffer(Handle<graphics::Framebuffer>) override {}

        void set_gpu_profiling(bool) override {}

      private:
        std::vector<UploadedTexture> m_uploaded_textures;
        u32 m_next_id{1};
    };
} // namespace test
