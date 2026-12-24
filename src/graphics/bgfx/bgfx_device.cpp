#include "bgfx_device.hpp"

#include <bgfx/bgfx.h>

#include "bgfx_device_context.hpp"
#include "bgfx_formats.hpp"
#include "bgfx_vertex_layout.hpp"
#include "metal_shaders.hpp"
#include "star/core/common.hpp"
#include "star/graphics/buffer.hpp"
#include "star/graphics/framebuffer.hpp"
#include "star/graphics/shader.hpp"
#include "star/graphics/texture.hpp"
#include "star/platform/window.hpp"

namespace star::graphics {
    static ShaderLanguage language_of(const bgfx::RendererType::Enum renderer) {
        switch (renderer) {
            case bgfx::RendererType::Metal:
                return ShaderLanguage::Metal;
            case bgfx::RendererType::Vulkan:
                return ShaderLanguage::SpirV;
            case bgfx::RendererType::OpenGL:
                return ShaderLanguage::Glsl;
            case bgfx::RendererType::OpenGLES:
                return ShaderLanguage::Essl;
            case bgfx::RendererType::Direct3D11:
            case bgfx::RendererType::Direct3D12:
                return ShaderLanguage::Dxbc;
            default:
                return ShaderLanguage::None;
        }
    }

#if defined(STAR_PLATFORM_APPLE)
    constexpr auto NATIVE_LANGUAGE = ShaderLanguage::Metal;
#elif defined(STAR_PLATFORM_WINDOWS)
    constexpr auto NATIVE_LANGUAGE = ShaderLanguage::Dxbc;
#else
    constexpr auto NATIVE_LANGUAGE = ShaderLanguage::SpirV;
#endif

    constexpr u32 TRANSIENT_VERTEX_BYTES = 24u << 20;

    u32 BGFXDevice::encode_buffer(const BufferKind kind, const u16 index) {
        return (static_cast<u32>(kind) << 16) | index;
    }

    BGFXDevice::BufferKind BGFXDevice::buffer_kind(const u32 id) {
        return static_cast<BufferKind>((id >> 16) & 0x7u);
    }

    BGFXDevice::BGFXDevice(const GraphicsDeviceConfig& config) {
        bgfx::Init init;
        bgfx::PlatformData platform_data{};

        if (config.platform.native_window_handle == nullptr && !config.draws_nothing) {
            STAR_LOG_ERROR(LogCategory::Graphics, "No window available for BGFX initialization");
            return;
        }

        platform_data.nwh = config.platform.native_window_handle;
        platform_data.ndt = config.platform.native_display_type;

        switch (config.platform.type) {
            case platform::NativeWindowHandleType::Wayland:
                platform_data.type = bgfx::NativeWindowHandleType::Wayland;
            default:
                break;
        }

        init.platformData = platform_data;
#ifdef STAR_PLATFORM_ANDROID
        init.type = bgfx::RendererType::Vulkan;
#else
        init.type = bgfx::RendererType::Count;
#endif
        if (config.draws_nothing)
            init.type = bgfx::RendererType::Noop;
        if (config.draws_in_software)
            init.vendorId = BGFX_PCI_ID_SOFTWARE_RASTERIZER;

        const auto size = config.window_size;

        init.resolution.width = static_cast<u32>(size.x);
        init.resolution.height = static_cast<u32>(size.y);
        init.debug = config.debug;
        init.profile = config.profile;
        const u32 reset_flags = (config.vsync ? BGFX_RESET_VSYNC : 0u);
        init.resolution.reset = reset_flags;
        init.limits.maxTransientVbSize = TRANSIENT_VERTEX_BYTES;

        if (!bgfx::init(init)) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Failed to initialize bgfx");
            return;
        }

        constexpr auto clear_hex = static_cast<uint32_t>(0x303030ff);

        bgfx::setPaletteColor(0, 0xFF000000);
        bgfx::setPaletteColor(1, clear_hex);
        bgfx::setPaletteColor(2, 0xFFFFFFFF);

        bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, clear_hex, 1.0f, 0);
        bgfx::setViewRect(0, 0, 0, init.resolution.width, init.resolution.height);

        m_initialized = true;
        m_config = config;

        const auto* caps = bgfx::getCaps();
        m_caps = DeviceCaps{
            .renderer_name = bgfx::getRendererName(caps->rendererType),
            .vendor_name = caps->vendorId == BGFX_PCI_ID_NONE ? "Unknown" : std::to_string(caps->vendorId),
            .max_texture_size = static_cast<int>(caps->limits.maxTextureSize),
            .max_texture_units = static_cast<int>(caps->limits.maxTextureSamplers),
            .supports_compute_shaders = (caps->supported & BGFX_CAPS_COMPUTE) != 0,
            .origin_bottom_left = caps->originBottomLeft,
            .homogeneous_depth = caps->homogeneousDepth,
            .times_passes = caps->rendererType != bgfx::RendererType::Metal,
            .shader_language = config.draws_nothing ? NATIVE_LANGUAGE : language_of(caps->rendererType),
            .block_family = bgfx::isTextureValid(0, false, 1, bgfx::TextureFormat::BC7, BGFX_TEXTURE_NONE)
                                ? BlockFamily::Desktop
                                : BlockFamily::Mobile,
        };

        m_context = std::make_unique<BGFXDeviceContext>(this, config.platform.native_window_handle, reset_flags);
        m_context->resize(static_cast<u32>(size.x), static_cast<u32>(size.y));

        STAR_LOG_INFO(LogCategory::Graphics, "Graphics API: {} (origin_bottom_left={}, homogeneous_depth={})",
                      m_caps.renderer_name, m_caps.origin_bottom_left, m_caps.homogeneous_depth);
    }

    BGFXDevice::~BGFXDevice() {
        if (!m_initialized) {
            return;
        }

        m_context.reset();

        if (const bgfx::Stats* stats = bgfx::getStats()) {
            const u32 alive = stats->numTextures + stats->numFrameBuffers + stats->numPrograms + stats->numShaders +
                              stats->numVertexBuffers + stats->numIndexBuffers + stats->numUniforms;
            if (alive > 0) {
                STAR_LOG_WARN(LogCategory::Graphics,
                              "GPU resources alive at shutdown: {} textures, {} framebuffers, {} programs, "
                              "{} shaders, {} vb, {} ib, {} uniforms",
                              stats->numTextures, stats->numFrameBuffers, stats->numPrograms, stats->numShaders,
                              stats->numVertexBuffers, stats->numIndexBuffers, stats->numUniforms);
            }
        }

        bgfx::shutdown();
        m_initialized = false;
    }

    void BGFXDevice::set_gpu_profiling(const bool enabled) {
        if (m_gpu_profiling == enabled) {
            return;
        }
        m_gpu_profiling = enabled;
        bgfx::setDebug(enabled ? BGFX_DEBUG_PROFILER : BGFX_DEBUG_NONE);
        STAR_LOG_INFO(LogCategory::Graphics, "GPU profiling {}", enabled ? "enabled" : "disabled");
    }

    Handle<Buffer> BGFXDevice::create_buffer(const BufferDescriptor& descriptor) {
        const bgfx::Memory* mem = nullptr;
        if (descriptor.initial_data != nullptr) {
            mem = bgfx::copy(descriptor.initial_data, descriptor.size_in_bytes);
        }

        u32 handle_id = 0;
        const auto is_dynamic = descriptor.usage != BufferDescriptor::Usage::Static;

        switch (descriptor.type) {
            case BufferDescriptor::Type::Vertex:
            case BufferDescriptor::Type::Corner:
            case BufferDescriptor::Type::Skin: {
                const auto layout = descriptor.type == BufferDescriptor::Type::Skin ? create_skin_vertex_layout()
                                    : descriptor.type == BufferDescriptor::Type::Corner
                                        ? create_corner_vertex_layout()
                                        : create_standard_vertex_layout();

                bgfx::VertexBufferHandle bgfx_handle{};
                if (is_dynamic) {
                    const auto num_vertices = static_cast<u32>(descriptor.size_in_bytes / layout.getStride());
                    auto dynamic_handle = bgfx::createDynamicVertexBuffer(num_vertices, layout);

                    if (mem) {
                        bgfx::update(dynamic_handle, 0, mem);
                    }

                    bgfx_handle = reinterpret_cast<bgfx::VertexBufferHandle&>(dynamic_handle);
                } else {
                    if (!mem) {
                        STAR_LOG_ERROR(LogCategory::Graphics, "Static vertex buffer requires initial data");
                        return Handle<Buffer>{};
                    }
                    bgfx_handle = bgfx::createVertexBuffer(mem, layout);
                }

                if (!bgfx::isValid(bgfx_handle)) {
                    STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create vertex buffer");
                    return Handle<Buffer>{};
                }

                handle_id =
                    encode_buffer(is_dynamic ? BufferKind::DynamicVertex : BufferKind::StaticVertex, bgfx_handle.idx);
                break;
            }

            case BufferDescriptor::Type::Index16:
            case BufferDescriptor::Type::Index32: {
                const bool is_32bit = descriptor.type == BufferDescriptor::Type::Index32;
                const u32 flags = is_32bit ? BGFX_BUFFER_INDEX32 : 0;

                bgfx::IndexBufferHandle bgfx_handle;
                if (is_dynamic) {
                    const auto num_indices = static_cast<u32>(descriptor.size_in_bytes / (is_32bit ? 4 : 2));
                    auto dynamic_handle = bgfx::createDynamicIndexBuffer(num_indices, flags);
                    if (mem) {
                        bgfx::update(dynamic_handle, 0, mem);
                    }
                    bgfx_handle = reinterpret_cast<bgfx::IndexBufferHandle&>(dynamic_handle);
                } else {
                    if (!mem) {
                        STAR_LOG_ERROR(LogCategory::Graphics, "Static index buffer requires initial data");
                        return Handle<Buffer>{};
                    }
                    bgfx_handle = bgfx::createIndexBuffer(mem, flags);
                }

                if (!bgfx::isValid(bgfx_handle)) {
                    STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create index buffer");
                    return Handle<Buffer>{};
                }

                handle_id =
                    encode_buffer(is_dynamic ? BufferKind::DynamicIndex : BufferKind::StaticIndex, bgfx_handle.idx);
                break;
            }

            default:
                STAR_LOG_ERROR(LogCategory::Graphics, "Unsupported buffer type");
                return Handle<Buffer>{};
        }

        const bool is_index =
            descriptor.type == BufferDescriptor::Type::Index16 || descriptor.type == BufferDescriptor::Type::Index32;
        m_inventory.add({.kind = is_index ? ResourceKind::IndexBuffer : ResourceKind::VertexBuffer,
                         .id = handle_id,
                         .name = descriptor.name,
                         .bytes = descriptor.size_in_bytes});
        STAR_LOG_DEBUG(LogCategory::Graphics, "Created buffer (handle: {}, size: {} bytes)", handle_id,
                       descriptor.size_in_bytes);

        return Handle<Buffer>{handle_id, 0};
    }

    Handle<Texture> BGFXDevice::create_texture(const TextureDescriptor& descriptor) {
        const bgfx::Memory* mem = nullptr;
        if (descriptor.initial_data != nullptr) {
            mem = bgfx::copy(descriptor.initial_data, descriptor.size_in_bytes);
        }

        const bgfx::TextureFormat::Enum bgfx_format = to_bgfx_format(descriptor.format);

        u64 flags = BGFX_TEXTURE_NONE | BGFX_SAMPLER_NONE;
        if (descriptor.usage == TextureUsage::RenderTarget)
            flags |= descriptor.multisampled ? BGFX_TEXTURE_RT_MSAA_X4 : BGFX_TEXTURE_RT;
        if (descriptor.multisampled && is_depth(descriptor.format))
            flags |= BGFX_TEXTURE_RT_WRITE_ONLY;
        if (descriptor.wrap != TextureWrap::Repeat)
            flags |= BGFX_SAMPLER_V_CLAMP;
        if (descriptor.wrap == TextureWrap::Clamp)
            flags |= BGFX_SAMPLER_U_CLAMP;

        if (descriptor.is_pixelated)
            flags |= BGFX_SAMPLER_POINT;
        if (descriptor.is_srgb)
            flags |= BGFX_TEXTURE_SRGB;
        if (descriptor.is_written_by_compute)
            flags |= BGFX_TEXTURE_COMPUTE_WRITE;
        if (descriptor.depth > 1 && descriptor.wrap == TextureWrap::Clamp)
            flags |= BGFX_SAMPLER_W_CLAMP;

        const auto width = static_cast<u16>(descriptor.width);
        const auto height = static_cast<u16>(descriptor.height);
        const bool has_mips = descriptor.mip_levels > 1;
        const bgfx::TextureHandle bgfx_handle =
            descriptor.depth > 1 ? bgfx::createTexture3D(width, height, static_cast<u16>(descriptor.depth), has_mips,
                                                         bgfx_format, flags, mem)
                                 : bgfx::createTexture2D(width, height, has_mips, static_cast<u16>(descriptor.layers),
                                                         bgfx_format, flags, mem);

        if (!bgfx::isValid(bgfx_handle)) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create texture ({}x{})", descriptor.width,
                           descriptor.height);
            return Handle<Texture>{};
        }

        if (!descriptor.name.empty())
            bgfx::setName(bgfx_handle, descriptor.name.c_str());
        m_inventory.add(
            {.kind = descriptor.usage == TextureUsage::RenderTarget ? ResourceKind::Target : ResourceKind::Texture,
             .id = bgfx_handle.idx,
             .name = descriptor.name,
             .width = descriptor.width,
             .height = descriptor.height,
             .depth = descriptor.depth,
             .mip_levels = descriptor.mip_levels,
             .format = descriptor.format,
             .is_srgb = descriptor.is_srgb,
             .is_multisampled = descriptor.multisampled,
             .is_readable = (flags & BGFX_TEXTURE_RT_WRITE_ONLY) == 0,
             .bytes = bytes_of(descriptor)});
        return Handle<Texture>{bgfx_handle.idx, 0};
    }

    Handle<Texture> BGFXDevice::create_readback_texture(const u16 width, const u16 height, const TextureFormat format) {
        const bgfx::TextureHandle handle = bgfx::createTexture2D(width, height, false, 1, to_bgfx_format(format),
                                                                 BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
        if (!bgfx::isValid(handle)) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create read-back texture ({}x{})", width, height);
            return Handle<Texture>{};
        }
        return Handle<Texture>{handle.idx, 0};
    }

#ifdef STAR_PLATFORM_APPLE
    void BGFXDevice::compile_ahead(const std::span<const u8> bytecode) const {
        compile_metal_ahead(bytecode);
    }
#endif

    Handle<Shader> BGFXDevice::create_shader(const ShaderDescriptor& descriptor) {
        if (descriptor.stages.empty()) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Shader descriptor has no stages");
            return Handle<Shader>{};
        }

        bgfx::ShaderHandle vertex_shader = BGFX_INVALID_HANDLE;
        bgfx::ShaderHandle fragment_shader = BGFX_INVALID_HANDLE;
        bgfx::ShaderHandle compute_shader = BGFX_INVALID_HANDLE;
        const auto destroy_stages = [&] {
            for (const auto stage : {vertex_shader, fragment_shader, compute_shader})
                if (bgfx::isValid(stage))
                    bgfx::destroy(stage);
        };

        u32 uniform_bytes = 0;
        u64 bytecode = 0;
        for (const auto& stage : descriptor.stages) {
            if (stage.bytecode.empty()) {
                STAR_LOG_ERROR(LogCategory::Graphics, "Shader stage has no bytecode");
                continue;
            }
            uniform_bytes += uniform_block_size(stage.bytecode);
            bytecode += stage.bytecode.size();

            const auto* mem = bgfx::copy(stage.bytecode.data(), static_cast<u32>(stage.bytecode.size()));
            const auto shader_handle = bgfx::createShader(mem);

            if (!bgfx::isValid(shader_handle)) {
                STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create shader stage");
                destroy_stages();
                return Handle<Shader>{};
            }

            switch (stage.stage) {
                case ShaderDescriptor::Stage::Vertex:
                    vertex_shader = shader_handle;
                    break;
                case ShaderDescriptor::Stage::Fragment:
                    fragment_shader = shader_handle;
                    break;
                case ShaderDescriptor::Stage::Compute:
                    compute_shader = shader_handle;
                    break;
            }
        }

        bgfx::ProgramHandle program{};
        if (bgfx::isValid(compute_shader)) {
            program = bgfx::createProgram(compute_shader, true);
        } else if (bgfx::isValid(vertex_shader) && bgfx::isValid(fragment_shader)) {
            program = bgfx::createProgram(vertex_shader, fragment_shader, true);
        } else {
            STAR_LOG_ERROR(LogCategory::Graphics, "Invalid shader stage combination");
            destroy_stages();
            return Handle<Shader>{};
        }

        if (!bgfx::isValid(program)) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create shader program");
            return Handle<Shader>{};
        }

        STAR_LOG_DEBUG(LogCategory::Graphics, "Created shader program '{}' (handle: {})", descriptor.name, program.idx);

        const Handle<Shader> handle{program.idx, 0};
        m_inventory.add({.kind = ResourceKind::Shader, .id = handle.id, .name = descriptor.name, .bytes = bytecode});
        static_cast<BGFXDeviceContext&>(*m_context).set_uniform_cost(handle, uniform_bytes);
        return handle;
    }

    void BGFXDevice::destroy_buffer(Handle<Buffer> handle) {
        if (!handle.is_valid()) {
            return;
        }

        m_inventory.remove(ResourceKind::VertexBuffer, handle.id);
        const auto idx = static_cast<u16>(handle.id);
        switch (buffer_kind(handle.id)) {
            case BufferKind::StaticVertex: {
                if (const bgfx::VertexBufferHandle h{idx}; bgfx::isValid(h))
                    bgfx::destroy(h);
                break;
            }
            case BufferKind::DynamicVertex: {
                if (const bgfx::DynamicVertexBufferHandle h{idx}; bgfx::isValid(h))
                    bgfx::destroy(h);
                break;
            }
            case BufferKind::StaticIndex: {
                if (const bgfx::IndexBufferHandle h{idx}; bgfx::isValid(h))
                    bgfx::destroy(h);
                break;
            }
            case BufferKind::DynamicIndex: {
                if (const bgfx::DynamicIndexBufferHandle h{idx}; bgfx::isValid(h))
                    bgfx::destroy(h);
                break;
            }
        }

        STAR_LOG_DEBUG(LogCategory::Graphics, "Destroyed buffer (id: {}, idx: {})", handle.id, idx);
    }

    void BGFXDevice::destroy_texture(const Handle<Texture> handle) {
        if (!handle.is_valid()) {
            return;
        }

        m_inventory.remove(ResourceKind::Texture, handle.id);
        bgfx::TextureHandle bgfx_handle{static_cast<u16>(handle.id)};

        if (bgfx::isValid(bgfx_handle)) {
            bgfx::destroy(bgfx_handle);
        }
    }

    void BGFXDevice::destroy_shader(const Handle<Shader> handle) {
        if (!handle.is_valid()) {
            return;
        }

        m_inventory.remove(ResourceKind::Shader, handle.id);
        bgfx::ProgramHandle bgfx_handle{static_cast<u16>(handle.id)};

        if (bgfx::isValid(bgfx_handle)) {
            bgfx::destroy(bgfx_handle);
        }
    }

    Handle<Framebuffer> BGFXDevice::create_framebuffer(const FramebufferDescriptor& descriptor) {
        if (descriptor.width == 0 || descriptor.height == 0) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Invalid framebuffer dimensions");
            return Handle<Framebuffer>{};
        }

        if (descriptor.window) {
            const auto surface = bgfx::createFrameBuffer(descriptor.window, static_cast<u16>(descriptor.width),
                                                         static_cast<u16>(descriptor.height));
            if (bgfx::isValid(surface))
                return Handle<Framebuffer>{surface.idx, 0};
            STAR_LOG_ERROR(LogCategory::Graphics, "This device cannot draw on another window");
            return {};
        }

        std::vector<bgfx::Attachment> bgfx_attachments;
        const auto attach = [&bgfx_attachments](const Handle<Texture> texture, const u32 layer) {
            bgfx_attachments.emplace_back().init({static_cast<u16>(texture.id)}, bgfx::Access::Write,
                                                 static_cast<u16>(layer));
        };
        for (const auto color : descriptor.colors) {
            if (!color.is_valid()) {
                STAR_LOG_ERROR(LogCategory::Graphics, "Invalid color attachment texture");
                return {};
            }
            for (u32 layer = 0; layer < descriptor.layers; ++layer)
                attach(color, layer);
        }
        if (descriptor.depth.is_valid())
            attach(descriptor.depth, 0);

        if (bgfx_attachments.empty()) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Framebuffer must have at least one attachment");
            return {};
        }

        const auto num_attachments = static_cast<u8>(bgfx_attachments.size());
        const auto fb_handle = bgfx::createFrameBuffer(num_attachments, bgfx_attachments.data(), false);

        if (!bgfx::isValid(fb_handle)) {
            STAR_LOG_ERROR(LogCategory::Graphics, "Failed to create framebuffer ({}x{}, {} attachments)",
                           descriptor.width, descriptor.height, num_attachments);
            return Handle<Framebuffer>{};
        }

        STAR_LOG_DEBUG(LogCategory::Graphics, "Created framebuffer (handle: {}, size: {}x{}, attachments: {})",
                       fb_handle.idx, descriptor.width, descriptor.height, num_attachments);

        return Handle<Framebuffer>{fb_handle.idx, 0};
    }

    void BGFXDevice::destroy_framebuffer(const Handle<Framebuffer> handle) {
        if (!handle.is_valid()) {
            return;
        }

        if (const bgfx::FrameBufferHandle bgfx_handle{static_cast<u16>(handle.id)}; bgfx::isValid(bgfx_handle)) {
            bgfx::destroy(bgfx_handle);
            STAR_LOG_DEBUG(LogCategory::Graphics, "Destroyed framebuffer (handle: {})", handle.id);
        }
    }
} // namespace star::graphics
