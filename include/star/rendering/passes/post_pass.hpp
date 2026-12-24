#pragma once

#include <string_view>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/view_resources.hpp"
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
