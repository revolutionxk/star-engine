#pragma once

#include <string_view>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::graphics {
    class Device;
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class RenderTarget;
    class Viewport;

    namespace resource_names {
        inline constexpr std::string_view HDR = "hdr";
        inline constexpr std::string_view NORMAL = "normal";
        inline constexpr std::string_view VELOCITY = "velocity";
        inline constexpr std::string_view DEPTH = "depth";
        inline constexpr std::string_view HALF_DEPTH = "half_depth";
        inline constexpr std::string_view LIT = "lit";
        inline constexpr std::string_view DECALS = "decals";
        inline constexpr std::string_view AO = "ao";
        inline constexpr std::string_view REFLECTIONS = "reflections";
        inline constexpr std::string_view BEHIND = "behind";
        inline constexpr std::string_view FOG = "fog";
        inline constexpr std::string_view BLOOM = "bloom";
        inline constexpr std::string_view LDR = "ldr";
        inline constexpr std::string_view EXPOSURE = "exposure";
        inline constexpr std::string_view SKY_VIEW = "sky_view";
        inline constexpr std::string_view SKY_TRANSMITTANCE = "sky_transmittance";
    } // namespace resource_names

    [[nodiscard]] std::vector<const ImageEffect*> effects_of(resources::ShaderKind kind,
                                                             const PostProcessSettings& settings,
                                                             const resources::ResourceManager& resources);

    class PostPass : public IRenderPass {
      protected:
        PostPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                 resources::BuiltinShader shader);

        bool ensure_ready(graphics::DeviceContext& gpu);

        virtual void resolve_uniforms(graphics::DeviceContext& gpu) = 0;

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        const PostProcessSettings& m_settings;

        resources::BuiltinShader m_program;
        Handle<graphics::Shader> m_shader;

        graphics::UniformId m_post_params;
        bool m_uniforms_resolved = false;
    };
} // namespace star::rendering
