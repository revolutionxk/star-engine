#include "bgfx_device_context.hpp"

#include "bgfx/bgfx.h"
#include "bgfx/platform.h"
#include "bgfx_formats.hpp"
#include "bgfx_vertex_layout.hpp"
#include "star/core/common.hpp"

namespace star::graphics {
    constexpr u64 METAL_UNIFORM_BUFFER_SIZE = 8ull * 1024 * 1024;
    constexpr u64 RESERVED_UNIFORM_SPACE = 1024ull * 1024;

    static u64 uniform_capacity() {
        return bgfx::getRendererType() == bgfx::RendererType::Metal ? METAL_UNIFORM_BUFFER_SIZE - RESERVED_UNIFORM_SPACE
                                                                    : std::numeric_limits<u64>::max();
    }

    static u32 stencil_flags(const StencilState& stencil) {
        const u32 value = BGFX_STENCIL_FUNC_REF(stencil.value) | BGFX_STENCIL_FUNC_RMASK(0xff) |
                          BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP;
        switch (stencil.use) {
            case StencilUse::Replace:
                return value | BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_OP_PASS_Z_REPLACE;
            case StencilUse::Increment:
                return value | BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_OP_PASS_Z_INCRSAT;
            case StencilUse::Test:
                return value | BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_OP_PASS_Z_KEEP;
            case StencilUse::None:
                break;
        }
        return BGFX_STENCIL_NONE;
    }

    BGFXDeviceContext::BGFXDeviceContext(Device* device, void* native_window_handle, const u32 reset_flags)
        : DeviceContext(device, native_window_handle), m_reset_flags(reset_flags),
          m_uniform_budget(uniform_capacity()) {}

    BGFXDeviceContext::~BGFXDeviceContext() {
        for (const auto& handle : m_uniform_cache | std::views::values) {
            if (bgfx::isValid(handle)) {
                bgfx::destroy(handle);
            }
        }
        m_uniform_cache.clear();
    }

    void BGFXDeviceContext::touch(const u32 view_id) {
        bgfx::touch(static_cast<bgfx::ViewId>(view_id));
    }

    void BGFXDeviceContext::set_view_name(const u32 view_id, const std::string_view name) {
        bgfx::setViewName(static_cast<bgfx::ViewId>(view_id), name.data(), static_cast<i32>(name.size()));
    }

    FrameStats BGFXDeviceContext::frame_stats() const {
        const bgfx::Stats* s = bgfx::getStats();
        if (!s) {
            return {};
        }

        const f64 to_ms = 1000.0 / static_cast<f64>(s->cpuTimerFreq);
        const f64 gpu_to_ms = s->gpuTimerFreq > 0 ? 1000.0 / static_cast<f64>(s->gpuTimerFreq) : 0.0;

        u64 triangles = 0;
        for (const u32 count : s->numPrims) {
            triangles += count;
        }

        return FrameStats{
            .draw_calls = s->numDraw,
            .compute_calls = s->numCompute,
            .blit_calls = s->numBlit,
            .triangles = triangles,
            .cpu_frame_ms = static_cast<f64>(s->cpuTimeEnd - s->cpuTimeBegin) * to_ms,
            .gpu_frame_ms = static_cast<f64>(s->gpuTimeEnd - s->gpuTimeBegin) * gpu_to_ms,
            .wait_submit_ms = static_cast<f64>(s->waitSubmit) * to_ms,
            .wait_render_ms = static_cast<f64>(s->waitRender) * to_ms,
            .textures = s->numTextures,
            .framebuffers = s->numFrameBuffers,
            .programs = s->numPrograms,
            .uniform_count = s->numUniforms,
            .texture_memory = static_cast<u64>(s->textureMemoryUsed),
            .render_target_memory = static_cast<u64>(s->rtMemoryUsed),
            .transient_vb_used = static_cast<u64>(s->transientVbUsed),
            .transient_ib_used = static_cast<u64>(s->transientIbUsed),
        };
    }

    void BGFXDeviceContext::collect_view_stats(std::vector<ViewStats>& out) const {
        out.clear();

        const bgfx::Stats* s = bgfx::getStats();
        if (!s) {
            return;
        }

        const f64 cpu_to_ms = 1000.0 / static_cast<f64>(s->cpuTimerFreq);
        const f64 gpu_to_ms = s->gpuTimerFreq > 0 ? 1000.0 / static_cast<f64>(s->gpuTimerFreq) : 0.0;

        out.reserve(s->numViews);
        for (u16 i = 0; i < s->numViews; ++i) {
            const bgfx::ViewStats& v = s->viewStats[i];

            ViewStats entry{};
            entry.view_id = v.view;
            entry.cpu_ms = static_cast<f64>(v.cpuTimeEnd - v.cpuTimeBegin) * cpu_to_ms;
            entry.gpu_ms = static_cast<f64>(v.gpuTimeEnd - v.gpuTimeBegin) * gpu_to_ms;
            std::snprintf(entry.name, sizeof(entry.name), "%s", v.name);
            out.push_back(entry);
        }
    }

    void BGFXDeviceContext::end_frame() {
        m_frame_number = bgfx::frame();
        m_capture->next_frame();
        m_uploaded.clear();

        const u32 rejected = m_uniform_budget.next_frame();
        if (rejected > 0 && !m_out_of_uniform_space)
            STAR_LOG_WARN(LogCategory::Graphics, "Scene does not fit in one frame: {} draws skipped", rejected);
        m_out_of_uniform_space = rejected > 0;
    }

    Result<void, CaptureError> BGFXDeviceContext::capture_frame(const std::filesystem::path& folder) {
        return m_capture->begin(folder);
    }

    std::optional<std::filesystem::path> BGFXDeviceContext::take_capture() {
        return m_capture->take();
    }

    void BGFXDeviceContext::blit(const u32 view_id, const Handle<Texture> dst, const u16 dst_x, const u16 dst_y,
                                 const Handle<Texture> src, const u16 src_x, const u16 src_y, const u16 width,
                                 const u16 height) {
        bgfx::blit(static_cast<bgfx::ViewId>(view_id), bgfx::TextureHandle{static_cast<u16>(dst.id)}, dst_x, dst_y,
                   bgfx::TextureHandle{static_cast<u16>(src.id)}, src_x, src_y, width, height);
    }

    u32 BGFXDeviceContext::read_texture(const Handle<Texture> texture, void* data) {
        return bgfx::readTexture(bgfx::TextureHandle{static_cast<u16>(texture.id)}, data);
    }

    u32 BGFXDeviceContext::current_frame() const {
        return m_frame_number;
    }

    void BGFXDeviceContext::draw_to(void* native_window) {
        if (native_window == m_native_window_handle)
            return;
        m_native_window_handle = native_window;
        bgfx::PlatformData platform_data;
        platform_data.nwh = native_window;
        bgfx::setPlatformData(platform_data);
    }

    void BGFXDeviceContext::resize(const u32 width, const u32 height) {
        if (width == 0 || height == 0) {
            STAR_LOG_WARN(LogCategory::Graphics, "Invalid resize dimensions: {}x{}", width, height);
            return;
        }

        bgfx::reset(width, height, m_reset_flags);
        bgfx::setViewRect(m_current_view, 0, 0, width, height);

        STAR_LOG_DEBUG(LogCategory::Graphics, "Device context resized to {}x{}", width, height);
    }

    void BGFXDeviceContext::set_vsync(const bool enabled) {
        const u32 flags = enabled ? m_reset_flags | BGFX_RESET_VSYNC : m_reset_flags & ~BGFX_RESET_VSYNC;
        const bgfx::Stats* stats = bgfx::getStats();
        if (flags == m_reset_flags || !stats)
            return;
        m_reset_flags = flags;
        bgfx::reset(stats->width, stats->height, m_reset_flags);
    }

    void BGFXDeviceContext::set_view_clear(const u32 view_id, const ClearFlags flags, const u32 rgba, const f32 depth,
                                           const u8 stencil) {
        m_current_view = view_id;

        u16 bgfx_flags = BGFX_CLEAR_NONE;
        if (has_flag(flags, ClearFlags::Color))
            bgfx_flags |= BGFX_CLEAR_COLOR;
        if (has_flag(flags, ClearFlags::Depth))
            bgfx_flags |= BGFX_CLEAR_DEPTH;
        if (has_flag(flags, ClearFlags::Stencil))
            bgfx_flags |= BGFX_CLEAR_STENCIL;

        bgfx::setViewClear(static_cast<bgfx::ViewId>(view_id), bgfx_flags, rgba, depth, stencil);
    }

    void BGFXDeviceContext::set_view_rect(const u32 view_id, const u16 x, const u16 y, const u16 width,
                                          const u16 height) {
        bgfx::setViewRect(static_cast<bgfx::ViewId>(view_id), x, y, width, height);
    }

    void BGFXDeviceContext::set_view_transform(const u32 view_id, const Matrix4& view, const Matrix4& projection) {
        bgfx::setViewTransform(static_cast<bgfx::ViewId>(view_id), view.data(), projection.data());
    }

    void BGFXDeviceContext::reset_view(const u32 view_id) {
        const auto view = static_cast<bgfx::ViewId>(view_id);
        bgfx::setViewFrameBuffer(view, BGFX_INVALID_HANDLE);
        bgfx::setViewClear(view, BGFX_CLEAR_NONE);
        bgfx::setViewScissor(view);
        bgfx::setViewMode(view, bgfx::ViewMode::Default);
    }

    void BGFXDeviceContext::keep_draw_order(const u32 view_id, const bool keep) {
        bgfx::setViewMode(static_cast<bgfx::ViewId>(view_id),
                          keep ? bgfx::ViewMode::Sequential : bgfx::ViewMode::Default);
    }

    void BGFXDeviceContext::divert(const Handle<Framebuffer> window, const Handle<Framebuffer> image) {
        if (image.is_valid())
            m_diversions.insert_or_assign(window.id, image);
        else
            m_diversions.erase(window.id);
    }

    void BGFXDeviceContext::set_view_framebuffer(const u32 view_id, Handle<Framebuffer> handle) {
        if (const auto diverted = m_diversions.find(handle.id); diverted != m_diversions.end())
            handle = diverted->second;
        if (!handle.is_valid()) {
            bgfx::setViewFrameBuffer(static_cast<bgfx::ViewId>(view_id), BGFX_INVALID_HANDLE);
            return;
        }

        if (const bgfx::FrameBufferHandle fb{static_cast<u16>(handle.id)}; bgfx::isValid(fb)) {
            bgfx::setViewFrameBuffer(static_cast<bgfx::ViewId>(view_id), fb);
        } else {
            STAR_LOG_WARN(LogCategory::Graphics, "Invalid framebuffer handle for view {}", view_id);
        }
    }

    void BGFXDeviceContext::set_vertex_buffer(const u8 stream, const Handle<Buffer> handle) {
        if (!handle.is_valid()) {
            STAR_LOG_WARN(LogCategory::Graphics, "Attempted to set invalid vertex buffer");
            return;
        }

        if (const bgfx::VertexBufferHandle vb{static_cast<u16>(handle.id)}; bgfx::isValid(vb)) {
            bgfx::setVertexBuffer(stream, vb);
        } else {
            if (const bgfx::DynamicVertexBufferHandle dvb{static_cast<u16>(handle.id)}; bgfx::isValid(dvb)) {
                bgfx::setVertexBuffer(stream, dvb);
            }
        }
    }

    void BGFXDeviceContext::set_index_range(const Handle<Buffer> handle, const u32 first, const u32 count) {
        if (const bgfx::IndexBufferHandle buffer{static_cast<u16>(handle.id)}; bgfx::isValid(buffer))
            bgfx::setIndexBuffer(buffer, first, count);
    }

    void BGFXDeviceContext::set_index_buffer(const Handle<Buffer> handle) {
        if (!handle.is_valid()) {
            STAR_LOG_WARN(LogCategory::Graphics, "Attempted to set invalid index buffer");
            return;
        }

        if (const bgfx::IndexBufferHandle ib{static_cast<u16>(handle.id)}; bgfx::isValid(ib)) {
            bgfx::setIndexBuffer(ib);
        } else {
            if (const bgfx::DynamicIndexBufferHandle dib{static_cast<u16>(handle.id)}; bgfx::isValid(dib)) {
                bgfx::setIndexBuffer(dib);
            }
        }
    }

    bool BGFXDeviceContext::set_instances(const std::span<const Vector4> data, const u32 vectors_each) {
        const auto count = static_cast<u32>(data.size()) / vectors_each;
        const auto stride = static_cast<u16>(vectors_each * sizeof(Vector4));
        if (bgfx::getAvailInstanceDataBuffer(count, stride) < count)
            return false;
        bgfx::InstanceDataBuffer buffer{};
        bgfx::allocInstanceDataBuffer(&buffer, count, stride);
        std::memcpy(buffer.data, data.data(), data.size_bytes());
        bgfx::setInstanceDataBuffer(&buffer);
        return true;
    }

    static u32 sampler_flags(const Sampling sampling) {
        constexpr u32 CLAMPED = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_W_CLAMP;
        switch (sampling) {
            case Sampling::Point:
                return CLAMPED | BGFX_SAMPLER_POINT;
            case Sampling::Compare:
                return CLAMPED | BGFX_SAMPLER_COMPARE_LEQUAL;
            case Sampling::AsCreated:
                break;
        }
        return std::numeric_limits<u32>::max();
    }

    void BGFXDeviceContext::set_texture(const UniformId sampler, const u8 stage, const Handle<Texture> handle,
                                        const Sampling sampling) {
        if (handle.is_valid() && sampler.is_valid())
            bgfx::setTexture(stage, bgfx::UniformHandle{sampler.index},
                             bgfx::TextureHandle{static_cast<u16>(handle.id)}, sampler_flags(sampling));
    }

    void BGFXDeviceContext::set_image(const u8 stage, const Handle<Texture> handle, const ImageAccess access,
                                      const TextureFormat format) {
        const auto as = access == ImageAccess::Read    ? bgfx::Access::Read
                        : access == ImageAccess::Write ? bgfx::Access::Write
                                                       : bgfx::Access::ReadWrite;
        bgfx::setImage(stage, bgfx::TextureHandle{static_cast<u16>(handle.id)}, 0, as, to_bgfx_format(format));
    }

    void BGFXDeviceContext::update_texture(const Handle<Texture> handle, const u32 width, const u32 height,
                                           const void* data, const std::size_t size_in_bytes, const u32 first_row) {
        bgfx::updateTexture2D(bgfx::TextureHandle{static_cast<u16>(handle.id)}, 0, 0, 0, static_cast<u16>(first_row),
                              static_cast<u16>(width), static_cast<u16>(height),
                              bgfx::copy(data, static_cast<u32>(size_in_bytes)));
    }

    UniformId BGFXDeviceContext::uniform(const std::string_view name, const UniformType type, const u16 num,
                                         const UniformRate rate) {
        if (const auto it = m_uniform_cache.find(name); it != m_uniform_cache.end()) {
            return UniformId{it->second.idx};
        }

        bgfx::UniformType::Enum bgfx_type;
        switch (type) {
            case UniformType::Mat3:
                bgfx_type = bgfx::UniformType::Mat3;
                break;
            case UniformType::Mat4:
                bgfx_type = bgfx::UniformType::Mat4;
                break;
            case UniformType::Sampler:
                bgfx_type = bgfx::UniformType::Sampler;
                break;
            case UniformType::Vec4:
            default:
                bgfx_type = bgfx::UniformType::Vec4;
                break;
        }

        const std::string key{name};
        const bgfx::UniformHandle handle = bgfx::createUniform(
            key.c_str(), rate == UniformRate::View ? bgfx::UniformFreq::View : bgfx::UniformFreq::Draw, bgfx_type, num);
        if (!bgfx::isValid(handle)) {
            STAR_LOG_WARN(LogCategory::Graphics, "Failed to create uniform '{}'", name);
            return {};
        }

        m_uniform_cache.emplace(key, handle);
        return UniformId{handle.idx};
    }

    void BGFXDeviceContext::set_uniform(const UniformId id, const void* data, const u16 num) {
        if (!id.is_valid()) {
            return;
        }
        bgfx::setUniform(bgfx::UniformHandle{id.index}, data, num);
    }

    void BGFXDeviceContext::set_view_uniform(const u32 view_id, const UniformId id, const void* data, const u16 num) {
        if (id.is_valid())
            bgfx::setViewUniform(static_cast<bgfx::ViewId>(view_id), bgfx::UniformHandle{id.index}, data, num);
    }

    void BGFXDeviceContext::set_transform(const Matrix4& model) {
        bgfx::setTransform(model.data());
    }

    void BGFXDeviceContext::set_pipeline_state(const PipelineState& state) {
        u64 flags = state.color_write ? BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A : 0;

        if (state.depth_write)
            flags |= BGFX_STATE_WRITE_Z;

        switch (state.depth_test) {
            case DepthTest::Less:
                flags |= BGFX_STATE_DEPTH_TEST_LESS;
                break;
            case DepthTest::LessEqual:
                flags |= BGFX_STATE_DEPTH_TEST_LEQUAL;
                break;
            case DepthTest::Equal:
                flags |= BGFX_STATE_DEPTH_TEST_EQUAL;
                break;
            case DepthTest::Always:
                flags |= BGFX_STATE_DEPTH_TEST_ALWAYS;
                break;
            case DepthTest::None:
                break;
        }

        switch (state.cull) {
            case CullMode::Back:
                flags |= BGFX_STATE_CULL_CCW;
                break;
            case CullMode::Front:
                flags |= BGFX_STATE_CULL_CW;
                break;
            case CullMode::None:
                break;
        }

        switch (state.blend_mode) {
            case BlendMode::AlphaBlend:
                flags |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
                break;
            case BlendMode::Additive:
                flags |= BGFX_STATE_BLEND_ADD;
                break;
            case BlendMode::Premultiplied:
                flags |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA);
                break;
            case BlendMode::Covering:
                flags |= BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA,
                                                        BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_INV_SRC_ALPHA);
                break;
            case BlendMode::Opaque:
            default:
                break;
        }

        switch (state.primitive) {
            case PrimitiveType::Lines:
                flags |= BGFX_STATE_PT_LINES;
                break;
            case PrimitiveType::Points:
                flags |= BGFX_STATE_PT_POINTS;
                break;
            case PrimitiveType::Triangles:
            default:
                break;
        }

        if (state.wireframe && state.primitive == PrimitiveType::Triangles)
            flags |= BGFX_STATE_PT_LINES;

        flags |= BGFX_STATE_MSAA;

        m_next_state = flags;
        bgfx::setStencil(stencil_flags(state.stencil));
    }

    void BGFXDeviceContext::set_scissor(const u16 x, const u16 y, const u16 width, const u16 height) {
        bgfx::setScissor(x, y, width, height);
    }

    u32 BGFXDeviceContext::submit_internal(const u32 view_id, const Handle<Shader> program, const u8 discard_flags) {
        if (!program.is_valid()) {
            STAR_LOG_WARN(LogCategory::Graphics, "Attempted to submit with invalid shader program");
            return 0;
        }

        const bgfx::ProgramHandle prog{static_cast<u16>(program.id)};
        if (!bgfx::isValid(prog)) {
            STAR_LOG_WARN(LogCategory::Graphics, "Invalid BGFX program handle");
            return 0;
        }
        const u64 state = m_next_state != 0 ? m_next_state
                                            : BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z |
                                                  BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_CULL_CCW | BGFX_STATE_MSAA;
        m_next_state = 0;

        bgfx::setState(state);
        bgfx::submit(static_cast<bgfx::ViewId>(view_id), prog, 0, discard_flags);
        m_uniform_budget.spend(program.id);

        return 1;
    }

    void BGFXDeviceContext::set_uniform_cost(const Handle<Shader> program, const u32 bytes) {
        m_uniform_budget.set_cost(program.id, bytes);
    }

    bool BGFXDeviceContext::has_room_for(const Handle<Shader> program) {
        return m_uniform_budget.has_room_for(program.id);
    }

    u32 BGFXDeviceContext::submit(const u32 view_id, const Handle<Shader> program) {
        return submit_internal(view_id, program, BGFX_DISCARD_ALL);
    }

    void BGFXDeviceContext::dispatch(const u32 view_id, const Handle<Shader> program, const u32 x, const u32 y,
                                     const u32 z) {
        bgfx::dispatch(static_cast<bgfx::ViewId>(view_id), bgfx::ProgramHandle{static_cast<u16>(program.id)}, x, y, z);
    }

    void BGFXDeviceContext::set_transient_vertex_buffer(const u8 stream, const void* data, const u32 num_vertices,
                                                        const VertexLayoutType layout_type) {
        const bgfx::VertexLayout layout = vertex_layout(layout_type);

        if (bgfx::getAvailTransientVertexBuffer(num_vertices, layout) < num_vertices) {
            STAR_LOG_WARN(LogCategory::Graphics, "Not enough transient vertex buffer space for {} vertices",
                          num_vertices);
            return;
        }

        bgfx::TransientVertexBuffer tvb{};
        bgfx::allocTransientVertexBuffer(&tvb, num_vertices, layout);
        std::memcpy(tvb.data, data, static_cast<size_t>(num_vertices) * layout.getStride());
        bgfx::setVertexBuffer(stream, &tvb);
    }

    void BGFXDeviceContext::set_transient_index_buffer(const void* data, const u32 num_indices, const bool is_32bit) {
        const u32 index_size = is_32bit ? 4 : 2;
        if (bgfx::getAvailTransientIndexBuffer(num_indices, is_32bit) < num_indices) {
            STAR_LOG_WARN(LogCategory::Graphics, "Not enough transient index buffer space for {} indices", num_indices);
            return;
        }

        bgfx::TransientIndexBuffer tib{};
        bgfx::allocTransientIndexBuffer(&tib, num_indices, is_32bit);
        std::memcpy(tib.data, data, static_cast<size_t>(num_indices) * index_size);
        bgfx::setIndexBuffer(&tib);
    }

    std::optional<u32> BGFXDeviceContext::upload_geometry(const void* vertices, const u32 num_vertices,
                                                          const VertexLayoutType layout_type,
                                                          const std::span<const u32> indices) {
        const auto layout = vertex_layout(layout_type);
        const auto num_indices = static_cast<u32>(indices.size());
        if (num_vertices == 0 || num_indices == 0)
            return std::nullopt;
        if (bgfx::getAvailTransientVertexBuffer(num_vertices, layout) < num_vertices ||
            bgfx::getAvailTransientIndexBuffer(num_indices, true) < num_indices) {
            STAR_LOG_WARN(LogCategory::Graphics, "Not enough transient space for {} vertices and {} indices",
                          num_vertices, num_indices);
            return std::nullopt;
        }

        auto& [vertex_buffer, index_buffer] = m_uploaded.emplace_back();
        bgfx::allocTransientVertexBuffer(&vertex_buffer, num_vertices, layout);
        std::memcpy(vertex_buffer.data, vertices, static_cast<std::size_t>(num_vertices) * layout.getStride());
        bgfx::allocTransientIndexBuffer(&index_buffer, num_indices, true);
        std::memcpy(index_buffer.data, indices.data(), indices.size_bytes());
        return static_cast<u32>(m_uploaded.size()) - 1;
    }

    void BGFXDeviceContext::set_uploaded_geometry(const u32 geometry, const u32 first_index, const u32 num_indices) {
        const auto& [vertex_buffer, index_buffer] = m_uploaded.at(geometry);
        bgfx::setVertexBuffer(0, &vertex_buffer);
        bgfx::setIndexBuffer(&index_buffer, first_index, num_indices);
    }
} // namespace star::graphics
