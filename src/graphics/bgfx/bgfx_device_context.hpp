#pragma once
#include <unordered_map>
#include <vector>

#include "bgfx/bgfx.h"
#include "frame_capture.hpp"
#include "star/graphics/device_context.hpp"
#include "uniform_budget.hpp"

namespace star::graphics {
    struct TransparentStringHash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(const std::string_view name) const noexcept {
            return std::hash<std::string_view>{}(name);
        }
    };

    class BGFXDeviceContext : public DeviceContext {
      public:
        BGFXDeviceContext(Device* device, void* native_window_handle, u32 reset_flags);
        ~BGFXDeviceContext() override;

        void end_frame() override;
        [[nodiscard]] Result<void, CaptureError> capture_frame(const std::filesystem::path& folder) override;
        [[nodiscard]] std::optional<std::filesystem::path> take_capture() override;

        void draw_to(void* native_window) override;
        void resize(u32 width, u32 height) override;
        void set_vsync(bool enabled) override;

        void touch(u32 view_id) override;
        void set_view_name(u32 view_id, std::string_view name) override;
        void set_view_clear(u32 view_id, ClearFlags flags, u32 rgba, f32 depth, u8 stencil) override;
        void set_view_rect(u32 view_id, u16 x, u16 y, u16 width, u16 height) override;
        void set_view_transform(u32 view_id, const Matrix4& view, const Matrix4& projection) override;
        void reset_view(u32 view_id) override;
        void keep_draw_order(u32 view_id, bool keep) override;
        void set_view_framebuffer(u32 view_id, Handle<Framebuffer> handle) override;
        void divert(Handle<Framebuffer> window, Handle<Framebuffer> image) override;

        void set_vertex_buffer(u8 stream, Handle<Buffer> handle) override;
        void set_index_buffer(Handle<Buffer> handle) override;
        void set_index_range(Handle<Buffer> handle, u32 first, u32 count) override;
        [[nodiscard]] bool set_instances(std::span<const Vector4> data, u32 vectors_each) override;
        void set_texture(UniformId sampler, u8 stage, Handle<Texture> handle, Sampling sampling) override;
        void set_image(u8 stage, Handle<Texture> handle, ImageAccess access, TextureFormat format) override;
        void update_texture(Handle<Texture> handle, u32 width, u32 height, const void* data, std::size_t size_in_bytes,
                            u32 first_row) override;
        void set_transient_vertex_buffer(u8 stream, const void* data, u32 num_vertices,
                                         VertexLayoutType layout_type) override;
        void set_transient_index_buffer(const void* data, u32 num_indices, bool is_32bit = false) override;
        [[nodiscard]] std::optional<u32> upload_geometry(const void* vertices, u32 num_vertices,
                                                         VertexLayoutType layout_type,
                                                         std::span<const u32> indices) override;
        void set_uploaded_geometry(u32 geometry, u32 first_index, u32 num_indices) override;

        UniformId uniform(std::string_view name, UniformType type, u16 num, UniformRate rate) override;
        void set_uniform(UniformId id, const void* data, u16 num = 1) override;
        void set_view_uniform(u32 view_id, UniformId id, const void* data, u16 num = 1) override;

        void set_transform(const Matrix4& model) override;
        void set_pipeline_state(const PipelineState& state) override;
        void set_scissor(u16 x, u16 y, u16 width, u16 height) override;

        [[nodiscard]] bool has_room_for(Handle<Shader> program) override;
        u32 submit(u32 view_id, Handle<Shader> program) override;
        void dispatch(u32 view_id, Handle<Shader> program, u32 x, u32 y, u32 z) override;

        void blit(u32 view_id, Handle<Texture> dst, u16 dst_x, u16 dst_y, Handle<Texture> src, u16 src_x, u16 src_y,
                  u16 width, u16 height) override;
        u32 read_texture(Handle<Texture> texture, void* data) override;
        [[nodiscard]] u32 current_frame() const override;

        [[nodiscard]] FrameStats frame_stats() const override;
        void collect_view_stats(std::vector<ViewStats>& out) const override;

        void set_uniform_cost(Handle<Shader> program, u32 bytes);

      private:
        u32 submit_internal(u32 view_id, Handle<Shader> program, u8 discard_flags);

        struct UploadedGeometry {
            bgfx::TransientVertexBuffer vertices{};
            bgfx::TransientIndexBuffer indices{};
        };

        u32 m_current_view{0};
        u64 m_next_state{0};
        u32 m_frame_number{0};
        u32 m_reset_flags{0};
        std::unordered_map<std::string, bgfx::UniformHandle, TransparentStringHash, std::equal_to<>> m_uniform_cache;
        UniformBudget m_uniform_budget;
        std::unique_ptr<FrameCapture> m_capture{FrameCapture::create()};
        bool m_out_of_uniform_space{false};
        std::vector<UploadedGeometry> m_uploaded;
        std::unordered_map<u32, Handle<Framebuffer>> m_diversions;
    };
} // namespace star::graphics
