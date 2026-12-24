#include "builtin_shader_registry.hpp"

#include <algorithm>
#include <ranges>
#include <vector>

#include <embedded_shaders.hpp>

#include "star/graphics/device.hpp"

namespace star::resources {
    struct EmbeddedProgram {
        BuiltinShader id;
        bgfx::EmbeddedShader vertex;
        bgfx::EmbeddedShader fragment;
    };

    const EmbeddedProgram PROGRAMS[] = {
        {BuiltinShader::Color, BGFX_EMBEDDED_SHADER(v_surface), BGFX_EMBEDDED_SHADER(f_color)},
        {BuiltinShader::Geometry, BGFX_EMBEDDED_SHADER(v_surface), BGFX_EMBEDDED_SHADER(f_geometry)},
        {BuiltinShader::GeometryMasked, BGFX_EMBEDDED_SHADER(v_surface), BGFX_EMBEDDED_SHADER(f_geometry_masked)},
        {BuiltinShader::TerrainColor, BGFX_EMBEDDED_SHADER(v_surface), BGFX_EMBEDDED_SHADER(f_terrain_color)},
        {BuiltinShader::TerrainGeometry, BGFX_EMBEDDED_SHADER(v_surface), BGFX_EMBEDDED_SHADER(f_terrain_geometry)},
        {BuiltinShader::GrassColor, BGFX_EMBEDDED_SHADER(v_grass), BGFX_EMBEDDED_SHADER(f_grass_color)},
        {BuiltinShader::GrassGeometry, BGFX_EMBEDDED_SHADER(v_grass_geometry), BGFX_EMBEDDED_SHADER(f_grass_geometry)},
        {BuiltinShader::GrassShadow, BGFX_EMBEDDED_SHADER(v_grass_shadow), BGFX_EMBEDDED_SHADER(f_shadow)},
        {BuiltinShader::Water, BGFX_EMBEDDED_SHADER(v_water), BGFX_EMBEDDED_SHADER(f_water)},
        {BuiltinShader::Behind, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_behind)},
        {BuiltinShader::ImGui, BGFX_EMBEDDED_SHADER(v_imgui), BGFX_EMBEDDED_SHADER(f_imgui)},
        {BuiltinShader::Sky, BGFX_EMBEDDED_SHADER(v_sky), BGFX_EMBEDDED_SHADER(f_sky)},
        {BuiltinShader::Skybox, BGFX_EMBEDDED_SHADER(v_sky), BGFX_EMBEDDED_SHADER(f_skybox)},
        {BuiltinShader::SkyTransmittance, BGFX_EMBEDDED_SHADER(v_fullscreen),
         BGFX_EMBEDDED_SHADER(f_sky_transmittance)},
        {BuiltinShader::SkyMultiScatter, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_sky_multiscatter)},
        {BuiltinShader::SkyView, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_sky_view)},
        {BuiltinShader::SkyCapture, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_sky_capture)},
        {BuiltinShader::Debug, BGFX_EMBEDDED_SHADER(v_debug), BGFX_EMBEDDED_SHADER(f_debug)},
        {BuiltinShader::DebugSolid, BGFX_EMBEDDED_SHADER(v_debug_solid), BGFX_EMBEDDED_SHADER(f_debug)},
        {BuiltinShader::Decal, BGFX_EMBEDDED_SHADER(v_decal), BGFX_EMBEDDED_SHADER(f_decal)},
        {BuiltinShader::Preview, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_preview)},
        {BuiltinShader::PreviewMesh, BGFX_EMBEDDED_SHADER(v_preview_mesh), BGFX_EMBEDDED_SHADER(f_preview_mesh)},
        {BuiltinShader::Grid, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_grid)},
        {BuiltinShader::Picking, BGFX_EMBEDDED_SHADER(v_pick), BGFX_EMBEDDED_SHADER(f_pick)},
        {BuiltinShader::Shadow, BGFX_EMBEDDED_SHADER(v_shadow), BGFX_EMBEDDED_SHADER(f_shadow)},
        {BuiltinShader::ShadowMasked, BGFX_EMBEDDED_SHADER(v_shadow), BGFX_EMBEDDED_SHADER(f_shadow_masked)},
        {BuiltinShader::Tonemap, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_tonemap)},
        {BuiltinShader::BloomDown, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_bloom_down)},
        {BuiltinShader::BloomUp, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_bloom_up)},
        {BuiltinShader::Fxaa, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_fxaa)},
        {BuiltinShader::HalfDepth, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_half_depth)},
        {BuiltinShader::Ao, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_ao)},
        {BuiltinShader::AoBlur, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_ao_blur)},
        {BuiltinShader::AoUpsample, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_ao_upsample)},
        {BuiltinShader::Reflections, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_reflections)},
        {BuiltinShader::ReflectionsBlur, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_reflections_blur)},
        {BuiltinShader::FogSky, BGFX_EMBEDDED_SHADER(v_sky), BGFX_EMBEDDED_SHADER(f_fog_sky)},
        {BuiltinShader::Particle, BGFX_EMBEDDED_SHADER(v_particle), BGFX_EMBEDDED_SHADER(f_particle)},
        {BuiltinShader::Taa, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_taa)},
        {BuiltinShader::FocusPrepare, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_focus_prepare)},
        {BuiltinShader::FocusSpread, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_focus_spread)},
        {BuiltinShader::FocusGather, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_focus_gather)},
        {BuiltinShader::FocusMix, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_focus_mix)},
        {BuiltinShader::MotionTiles, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_motion_tiles)},
        {BuiltinShader::MotionSpread, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_motion_spread)},
        {BuiltinShader::MotionBlur, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_motion_blur)},
        {BuiltinShader::Clouds, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_clouds)},
        {BuiltinShader::CloudsSteady, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_clouds_steady)},
        {BuiltinShader::CloudsMix, BGFX_EMBEDDED_SHADER(v_sky), BGFX_EMBEDDED_SHADER(f_clouds_mix)},
        {BuiltinShader::IblBrdf, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_ibl_brdf)},
        {BuiltinShader::IblIrradiance, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_ibl_irradiance)},
        {BuiltinShader::IblPrefilter, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_ibl_prefilter)},
        {BuiltinShader::PanoramaFace, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_panorama_face)},
        {BuiltinShader::LumReduce, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_lum_reduce)},
        {BuiltinShader::Exposure, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_exposure)},
        {BuiltinShader::Copy, BGFX_EMBEDDED_SHADER(v_fullscreen), BGFX_EMBEDDED_SHADER(f_copy)},
        {BuiltinShader::Ui, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_ui)},
        {BuiltinShader::UiGradient, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_ui_gradient)},
        {BuiltinShader::UiPicture, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_ui_picture)},
        {BuiltinShader::UiBlend, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_ui_blend)},
        {BuiltinShader::UiBlur, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_ui_blur)},
        {BuiltinShader::UiShadow, BGFX_EMBEDDED_SHADER(v_ui), BGFX_EMBEDDED_SHADER(f_ui_shadow)},
    };

    struct EmbeddedCompute {
        BuiltinShader id;
        bgfx::EmbeddedShader shader;
    };

    const EmbeddedCompute COMPUTE_PROGRAMS[] = {
        {BuiltinShader::FogLight, BGFX_EMBEDDED_SHADER(c_fog_light)},
        {BuiltinShader::CloudNoise, BGFX_EMBEDDED_SHADER(c_cloud_noise)},
        {BuiltinShader::FogSum, BGFX_EMBEDDED_SHADER(c_fog_sum)},
        {BuiltinShader::ParticleStep, BGFX_EMBEDDED_SHADER(c_particle_step)},
        {BuiltinShader::ParticleSort, BGFX_EMBEDDED_SHADER(c_particle_sort)},
    };

    EmbeddedShaderPair embedded_pair_for(const BuiltinShader id) noexcept {
        const auto program = std::ranges::find(PROGRAMS, id, &EmbeddedProgram::id);
        if (program == std::end(PROGRAMS))
            return {nullptr, nullptr};
        return {&program->vertex, &program->fragment};
    }

    static std::span<const u8> code_for(const bgfx::EmbeddedShader& shader, const bgfx::RendererType::Enum renderer) {
        const auto match = std::ranges::find_if(shader.data, [renderer](const bgfx::EmbeddedShader::Data& data) {
            return data.type == renderer && data.size > 1;
        });
        if (match == std::end(shader.data))
            return {};
        return {match->data, match->size};
    }

    static std::vector<u8> bytecode_for(const bgfx::EmbeddedShader& shader, const bgfx::RendererType::Enum renderer) {
        return code_for(shader, renderer) | std::ranges::to<std::vector>();
    }

    std::vector<std::span<const u8>> embedded_code(const BuiltinShader id) {
        const auto renderer = bgfx::getCaps()->rendererType;
        if (const auto compute = std::ranges::find(COMPUTE_PROGRAMS, id, &EmbeddedCompute::id);
            compute != std::end(COMPUTE_PROGRAMS))
            return {code_for(compute->shader, renderer)};
        const auto pair = embedded_pair_for(id);
        if (!pair.vertex || !pair.fragment)
            return {};
        return {code_for(*pair.vertex, renderer), code_for(*pair.fragment, renderer)};
    }

    static Handle<graphics::Shader> create_compute_program(graphics::Device& device,
                                                           const bgfx::EmbeddedShader& shader) {
        const auto* caps = bgfx::getCaps();
        if ((caps->supported & BGFX_CAPS_COMPUTE) == 0)
            return {};
        graphics::ShaderDescriptor descriptor{.name = shader.name};
        descriptor.stages.push_back(
            {graphics::ShaderDescriptor::Stage::Compute, bytecode_for(shader, caps->rendererType)});
        return device.create_shader(descriptor);
    }

    Handle<graphics::Shader> create_embedded_program(graphics::Device& device, const BuiltinShader id) {
        if (const auto compute = std::ranges::find(COMPUTE_PROGRAMS, id, &EmbeddedCompute::id);
            compute != std::end(COMPUTE_PROGRAMS))
            return create_compute_program(device, compute->shader);

        const auto pair = embedded_pair_for(id);
        if (pair.vertex == nullptr || pair.fragment == nullptr) {
            return {};
        }

        const auto renderer = bgfx::getCaps()->rendererType;

        graphics::ShaderDescriptor descriptor;
        descriptor.name = pair.fragment->name;
        descriptor.stages.push_back({graphics::ShaderDescriptor::Stage::Vertex, bytecode_for(*pair.vertex, renderer)});
        descriptor.stages.push_back(
            {graphics::ShaderDescriptor::Stage::Fragment, bytecode_for(*pair.fragment, renderer)});
        return device.create_shader(descriptor);
    }

} // namespace star::resources
