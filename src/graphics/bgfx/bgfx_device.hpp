#pragma once
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"

namespace star::platform {
    class Window;
}

namespace star::graphics {
    struct BufferDescriptor;

    class BGFXDevice final : public Device {
        using Super = DeviceContext;

      public:
        explicit BGFXDevice(const GraphicsDeviceConfig& config);
        ~BGFXDevice() override;

        std::string name() const override {
            return "BGFX";
        }

        Handle<Buffer> create_buffer(const BufferDescriptor& descriptor) override;
        Handle<Texture> create_texture(const TextureDescriptor& descriptor) override;
        Handle<Texture> create_readback_texture(u16 width, u16 height, TextureFormat format) override;
        Handle<Shader> create_shader(const ShaderDescriptor& descriptor) override;
#ifdef STAR_PLATFORM_MACOS
        void compile_ahead(std::span<const u8> bytecode) const override;
#endif
        Handle<Framebuffer> create_framebuffer(const FramebufferDescriptor& descriptor) override;

        void destroy_buffer(Handle<Buffer> handle) override;
        void destroy_texture(Handle<Texture> handle) override;
        void destroy_shader(Handle<Shader> handle) override;
        void destroy_framebuffer(Handle<Framebuffer> handle) override;

        void set_gpu_profiling(bool enabled) override;

      private:
        enum class BufferKind : u32 {
            StaticVertex,
            DynamicVertex,
            StaticIndex,
            DynamicIndex,
        };

        static u32 encode_buffer(BufferKind kind, u16 index);
        static BufferKind buffer_kind(u32 id);
    };
} // namespace star::graphics
