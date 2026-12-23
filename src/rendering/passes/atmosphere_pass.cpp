#include "star/rendering/passes/atmosphere_pass.hpp"

#include "star/graphics/device.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr f32 GROUND_VIEW_HEIGHT = 0.002f;
    constexpr f32 NOTICEABLE_SUN_MOVE = 0.002f;
    constexpr u32 CAPTURE_WIDTH = 256;
    constexpr f32 NOTICEABLE_DRIFT = 250.0f;
    constexpr CloudSteps CAPTURED_CLOUDS{.along = 24.0f, .to_sun = 3.0f};

    static bool same_air(const AtmosphereSnapshot& a, const AtmosphereSnapshot& b) {
        return a.turbidity == b.turbidity && a.ground_color == b.ground_color;
    }

    static bool same_light(const AtmosphereSnapshot& a, const AtmosphereSnapshot& b) {
        return (a.sun_direction - b.sun_direction).length() < NOTICEABLE_SUN_MOVE && a.sun_light == b.sun_light;
    }

    AtmospherePass::AtmospherePass(graphics::Device& device, resources::ResourceManager& resources,
                                   RenderSystem& render_system)
        : m_device(device), m_resources(resources), m_render_system(render_system) {}

    bool AtmospherePass::create_targets() {
        if (m_capture.is_valid())
            return true;
        const std::vector format{graphics::TextureFormat::RGBA16F};
        return m_transmittance.create(m_device, 256, 64, format, {.name = "Sky transmittance"}) &&
               m_multi_scatter.create(m_device, 32, 32, format, {.name = "Sky scattering"}) &&
               m_capture.create(m_device, CAPTURE_WIDTH, CAPTURE_WIDTH / 2, format,
                                {.name = "Sky panorama", .wrap = graphics::TextureWrap::Panorama});
    }

    void AtmospherePass::resolve_uniforms(graphics::DeviceContext& gpu) {
        if (m_post_params.is_valid())
            return;
        m_uniforms.resolve(gpu);
        m_post_params = gpu.uniform("u_postParams", graphics::UniformType::Vec4);
        m_s_transmittance = gpu.uniform("s_transmittance", graphics::UniformType::Sampler);
        m_s_multi_scatter = gpu.uniform("s_multiScatter", graphics::UniformType::Sampler);
        m_cloud_shape = gpu.uniform("u_cloudShape", graphics::UniformType::Vec4);
    }

    void AtmospherePass::draw(const RenderContext& ctx, const std::string_view label, const RenderTarget& target,
                              const resources::BuiltinShader shader, const AtmosphereSnapshot& sky,
                              const f32 height) const {
        auto& gpu = ctx.gpu;
        const u32 view = ctx.frame.views.acquire(label);
        bind_target(gpu, view, target);

        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};
        gpu.set_uniform(m_post_params, &post);
        m_uniforms.upload(gpu, sky, height);
        if (shader != resources::BuiltinShader::SkyTransmittance)
            gpu.set_texture(m_s_transmittance, 0, m_transmittance.color_texture());
        if (shader == resources::BuiltinShader::SkyView || shader == resources::BuiltinShader::SkyCapture)
            gpu.set_texture(m_s_multi_scatter, 1, m_multi_scatter.color_texture());
        if (shader == resources::BuiltinShader::SkyCapture) {
            constexpr Vector4 CLEAR_SKY{};
            const auto& clouds = m_render_system.clouds();
            if (clouds.is_ready())
                clouds.bind(gpu, m_render_system.sun(), CAPTURED_CLOUDS, false);
            else
                gpu.set_uniform(m_cloud_shape, &CLEAR_SKY);
        }
        draw_fullscreen(gpu, view, m_resources.program(shader));
    }

    bool AtmospherePass::clouds_moved(const bool has_clouds) const {
        const auto& clouds = m_render_system.clouds();
        if (!has_clouds)
            return m_captured_clouds.has_value();
        return m_captured_clouds != clouds.look() ||
               (clouds.drift() - m_captured_drift).length() > NOTICEABLE_DRIFT * clouds.look()->size;
    }

    void AtmospherePass::render(const RenderContext& ctx) {
        const auto* scene = ctx.frame.scene;
        auto* viewport = ctx.frame.viewport;
        if (!scene || !scene->atmosphere || !viewport || !create_targets())
            return;

        using resources::BuiltinShader;
        const auto& sky = *scene->atmosphere;
        resolve_uniforms(ctx.gpu);

        const bool air_changed = !m_captured || !same_air(*m_captured, sky);
        if (air_changed) {
            draw(ctx, "SkyTransmittance", m_transmittance, BuiltinShader::SkyTransmittance, sky, 0.0f);
            draw(ctx, "SkyMultiScatter", m_multi_scatter, BuiltinShader::SkyMultiScatter, sky, 0.0f);
        }
        auto& clouds = m_render_system.clouds();
        const bool has_clouds = ctx.frame.quality.clouds != Detail::Off && clouds.look() && clouds.prepare(ctx);
        if (air_changed || !same_light(*m_captured, sky) || clouds_moved(has_clouds)) {
            draw(ctx, "SkyCapture", m_capture, BuiltinShader::SkyCapture, sky, GROUND_VIEW_HEIGHT);
            m_captured = sky;
            m_captured_clouds = has_clouds ? clouds.look() : std::nullopt;
            m_captured_drift = clouds.drift();
            ++m_revision;
        }
        m_render_system.set_environment({
            .map = m_capture.color_texture(),
            .width = m_capture.width(),
            .height = m_capture.height(),
            .revision = m_revision,
        });

        auto& res = viewport->resources();
        if (const auto* view = res.target("sky_view", 256, 144, graphics::TextureFormat::RGBA16F)) {
            draw(ctx, "SkyView", *view, BuiltinShader::SkyView, sky, sky_view_height(*viewport));
            res.publish(resource_names::SKY_VIEW, view->color_texture());
            res.publish(resource_names::SKY_TRANSMITTANCE, m_transmittance.color_texture());
        }
    }
} // namespace star::rendering
