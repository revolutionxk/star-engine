#pragma once

#include <memory>
#include <span>
#include <string>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/inventory.hpp"
#include "star/graphics/shader.hpp"
#include "star/graphics/texture.hpp"
#include "star/math/math.hpp"
#include "star/platform/platform_data.hpp"

namespace star::graphics {
    struct BufferDescriptor;
    struct TextureDescriptor;
    struct FramebufferDescriptor;

    struct Buffer;
    struct Texture;
    struct Framebuffer;

    class DeviceContext;

    enum class GraphicsAPI {
        Auto,
        BGFX,
    };

    struct GraphicsDeviceConfig {
        GraphicsAPI api = GraphicsAPI::Auto;
        platform::PlatformData platform{};
        Vector2 window_size{};
        bool vsync = true;
        bool debug = false;
        bool profile = false;
        bool draws_in_software = false;
        bool draws_nothing = false;
    };

    struct DeviceCaps {
        std::string renderer_name{};
        std::string vendor_name{};
        std::string version_string{};

        int max_texture_size = 0;
        int max_texture_units = 0;
        bool supports_compute_shaders = false;
        bool origin_bottom_left = false;
        bool homogeneous_depth = false;
        bool times_passes = false;
        ShaderLanguage shader_language = ShaderLanguage::None;
        BlockFamily block_family = BlockFamily::Desktop;
    };

    class Device {
      public:
        Device();
        virtual ~Device();

        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;

        virtual std::string name() const = 0;

        [[nodiscard]] const DeviceCaps& caps() const noexcept {
            return m_caps;
        }

        virtual Handle<Buffer> create_buffer(const BufferDescriptor& descriptor) = 0;
        virtual Handle<Texture> create_texture(const TextureDescriptor& descriptor) = 0;

        virtual Handle<Texture> create_readback_texture(u16 width, u16 height,
                                                        TextureFormat format = TextureFormat::RGBA8) = 0;
        virtual Handle<Shader> create_shader(const ShaderDescriptor& descriptor) = 0;

        virtual void compile_ahead(std::span<const u8> /*bytecode*/) const {}

        virtual Handle<Framebuffer> create_framebuffer(const FramebufferDescriptor& descriptor) = 0;

        virtual void destroy_buffer(Handle<Buffer> handle) = 0;
        virtual void destroy_texture(Handle<Texture> handle) = 0;
        virtual void destroy_shader(Handle<Shader> handle) = 0;
        virtual void destroy_framebuffer(Handle<Framebuffer> handle) = 0;

        virtual void set_gpu_profiling(bool enabled) = 0;

        [[nodiscard]] bool gpu_profiling() const noexcept {
            return m_gpu_profiling;
        }

        [[nodiscard]] const Inventory& inventory() const noexcept {
            return m_inventory;
        }

        bool is_initialized() const {
            return m_initialized;
        }

        DeviceContext* context() const {
            return m_context.get();
        }

        [[nodiscard]] static std::unique_ptr<Device> create(const GraphicsDeviceConfig& config);

      protected:
        bool m_initialized = false;
        GraphicsDeviceConfig m_config;
        DeviceCaps m_caps;
        bool m_gpu_profiling = false;
        Inventory m_inventory;
        std::unique_ptr<DeviceContext> m_context;
    };
} // namespace star::graphics
