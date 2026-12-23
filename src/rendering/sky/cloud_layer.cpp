#include "star/rendering/sky/cloud_layer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

#include "star/graphics/device.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr u32 WEATHER_SIZE = 256;
    constexpr f32 WEATHER_METERS = 18000.0f;
    constexpr u32 NOISE_SIDE = 128;
    constexpr u32 CELLS_PER_GROUP = 4;
    constexpr f32 SHAPE_METERS = 4600.0f;
    constexpr f32 WISP_METERS = 830.0f;
    constexpr f32 EXTINCTION = 0.03f;
    constexpr f32 SHADOW_CELL = 90.0f;
    constexpr f32 COVER_EDGE = 3.0f;
    constexpr f32 STOPPED_LIGHT = 2.6f;
    constexpr f32 LOWEST_SUN = 0.12f;

    static f32 random_at(const u32 x, const u32 y, const u32 seed) {
        u32 n = x * 374761393u + y * 668265263u + seed * 1274126177u;
        n = (n ^ (n >> 13)) * 1274126177u;
        return static_cast<f32>((n ^ (n >> 16)) & 0xffffffu) / 16777215.0f;
    }

    static f32 tiled_noise(const f32 x, const f32 y, const u32 period, const u32 seed) {
        const f32 fx = std::floor(x);
        const f32 fy = std::floor(y);
        const auto cell = [&](const u32 dx, const u32 dy) {
            return random_at((static_cast<u32>(fx) + dx) % period, (static_cast<u32>(fy) + dy) % period, seed);
        };
        const f32 u = math::smoothstep(0.0f, 1.0f, x - fx);
        const f32 v = math::smoothstep(0.0f, 1.0f, y - fy);
        return std::lerp(std::lerp(cell(0, 0), cell(1, 0), u), std::lerp(cell(0, 1), cell(1, 1), u), v);
    }

    static f32 layered_noise(const f32 x, const f32 y, u32 period, const u32 octaves, const u32 seed) {
        f32 sum = 0.0f;
        f32 share = 0.5f;
        for (u32 octave = 0; octave < octaves; ++octave) {
            sum +=
                share * tiled_noise(x * static_cast<f32>(period), y * static_cast<f32>(period), period, seed + octave);
            share *= 0.55f;
            period *= 2;
        }
        return sum;
    }

    static std::vector<f32> evened_out(const std::vector<f32>& values) {
        std::vector<u32> order(values.size());
        std::iota(order.begin(), order.end(), 0u);
        std::ranges::sort(order, {}, [&values](const u32 i) { return values[i]; });
        std::vector<f32> even(values.size());
        for (std::size_t rank = 0; rank < order.size(); ++rank)
            even[order[rank]] = static_cast<f32>(rank) / static_cast<f32>(order.size() - 1);
        return even;
    }

    CloudLayer::~CloudLayer() {
        for (const auto texture : {m_weather, m_noise})
            if (texture.is_valid())
                m_device.destroy_texture(texture);
    }

    f32 CloudLayer::weather_scale() const noexcept {
        return 1.0f / (WEATHER_METERS * m_look->size);
    }

    void CloudLayer::create_weather() {
        std::vector<f32> heights;
        for (u32 y = 0; y < WEATHER_SIZE; ++y)
            for (u32 x = 0; x < WEATHER_SIZE; ++x) {
                const f32 u = static_cast<f32>(x) / WEATHER_SIZE;
                const f32 v = static_cast<f32>(y) / WEATHER_SIZE;
                m_cover.push_back(layered_noise(u, v, 6, 5, 1));
                heights.push_back(layered_noise(u, v, 5, 3, 40));
            }
        m_cover = evened_out(m_cover);
        heights = evened_out(heights);

        std::vector<u8> texels;
        texels.reserve(m_cover.size() * 4);
        for (std::size_t i = 0; i < m_cover.size(); ++i)
            texels.insert(texels.end(), {static_cast<u8>(m_cover[i] * 255.0f + 0.5f),
                                         static_cast<u8>(heights[i] * 255.0f + 0.5f), 0, 255});
        m_weather = m_device.create_texture({.width = WEATHER_SIZE,
                                             .height = WEATHER_SIZE,
                                             .initial_data = texels.data(),
                                             .size_in_bytes = texels.size(),
                                             .name = "Weather"});
    }

    bool CloudLayer::prepare(const RenderContext& ctx) {
        if (m_noise.is_valid())
            return true;
        const auto program = ctx.frame.resources.program(resources::BuiltinShader::CloudNoise);
        if (!m_device.caps().supports_compute_shaders || !program.is_valid())
            return false;
        m_noise = m_device.create_texture({.width = NOISE_SIDE,
                                           .height = NOISE_SIDE,
                                           .depth = NOISE_SIDE,
                                           .is_written_by_compute = true,
                                           .name = "Cloud noise"});
        if (!m_noise.is_valid())
            return false;

        using graphics::UniformType;
        auto& gpu = ctx.gpu;
        m_uniforms = {
            .shape = gpu.uniform("u_cloudShape", UniformType::Vec4),
            .scale = gpu.uniform("u_cloudScale", UniformType::Vec4),
            .drift = gpu.uniform("u_cloudDrift", UniformType::Vec4),
            .color = gpu.uniform("u_cloudColor", UniformType::Vec4),
            .sun = gpu.uniform("u_cloudSun", UniformType::Vec4),
            .sun_color = gpu.uniform("u_cloudSunColor", UniformType::Vec4),
            .weather = gpu.uniform("s_weather", UniformType::Sampler),
            .noise = gpu.uniform("s_cloudNoise", UniformType::Sampler),
        };
        constexpr u32 GROUPS = NOISE_SIDE / CELLS_PER_GROUP;
        gpu.set_image(0, m_noise, graphics::ImageAccess::Write, graphics::TextureFormat::RGBA8);
        gpu.dispatch(ctx.frame.views.acquire("CloudNoise"), program, GROUPS, GROUPS, GROUPS);
        return true;
    }

    void CloudLayer::bind(graphics::DeviceContext& gpu, const SunLight& sun, const CloudSteps& steps,
                          const bool is_among) const {
        const auto set = [&gpu](const graphics::UniformId id, const Vector4& value) { gpu.set_uniform(id, &value); };
        const auto& look = *m_look;
        set(m_uniforms.shape, {look.coverage, EXTINCTION * look.density, look.height, std::max(look.thickness, 1.0f)});
        set(m_uniforms.scale,
            {weather_scale(), 1.0f / (SHAPE_METERS * look.size), 1.0f / (WISP_METERS * look.size), look.wisps});
        set(m_uniforms.drift, {m_drift.x, m_drift.y, 0.0f, is_among ? 1.0f : 0.0f});
        set(m_uniforms.color, {look.color.x, look.color.y, look.color.z, steps.along});
        set(m_uniforms.sun, {sun.direction.x, sun.direction.y, sun.direction.z, 0.0f});
        set(m_uniforms.sun_color, {sun.color.x, sun.color.y, sun.color.z, steps.to_sun});
        gpu.set_texture(m_uniforms.weather, 3, m_weather);
        gpu.set_texture(m_uniforms.noise, 4, m_noise);
    }

    void CloudLayer::update(const std::optional<components::Clouds>& clouds, const f32 delta_time) {
        m_look = clouds && clouds->enabled && clouds->coverage > 0.0f ? clouds : std::nullopt;
        if (!m_look)
            return;
        if (m_cover.empty())
            create_weather();
        m_drift = m_drift + m_look->wind * delta_time;
    }

    f32 CloudLayer::cover_at(const f32 x, const f32 z) const {
        const auto wrapped = [](const f32 value) {
            const f32 share = value - std::floor(value);
            return share * WEATHER_SIZE - 0.5f;
        };
        const f32 scale = weather_scale();
        const f32 u = wrapped((x - m_drift.x) * scale);
        const f32 v = wrapped((z - m_drift.y) * scale);
        const f32 fu = std::floor(u);
        const f32 fv = std::floor(v);
        const auto taken = [&](const i32 dx, const i32 dy) {
            const auto column = static_cast<u32>(static_cast<i32>(fu) + dx + WEATHER_SIZE) % WEATHER_SIZE;
            const auto row = static_cast<u32>(static_cast<i32>(fv) + dy + WEATHER_SIZE) % WEATHER_SIZE;
            return m_cover[row * WEATHER_SIZE + column];
        };
        const f32 cover =
            std::lerp(std::lerp(taken(0, 0), taken(1, 0), u - fu), std::lerp(taken(0, 1), taken(1, 1), u - fu), v - fv);
        return std::clamp((cover - (1.0f - m_look->coverage)) * COVER_EDGE, 0.0f, 1.0f);
    }

    void CloudLayer::add_shadows(std::vector<Vector4>& table, const Vector3& eye, const Vector3& towards_sun) {
        m_shadow_place = {};
        if (!m_look || m_look->shadows <= 0.0f || towards_sun.y <= 0.0f)
            return;
        const f32 cell = SHADOW_CELL * std::max(m_look->size, 0.5f);
        const f32 middle = m_look->height + m_look->thickness * 0.25f;
        const f32 slant = (middle - eye.y) / std::max(towards_sun.y, LOWEST_SUN);
        const auto corner = [cell](const f32 center) {
            return (std::floor(center / cell) - static_cast<f32>(SHADOW_CELLS / 2)) * cell;
        };
        const f32 left = corner(eye.x + towards_sun.x * slant);
        const f32 top = corner(eye.z + towards_sun.z * slant);
        const f32 stopped = STOPPED_LIGHT * m_look->density * std::sqrt(m_look->thickness / 1600.0f);

        const auto first = static_cast<f32>(table.size());
        f32 sum = 0.0f;
        m_shadow_place = {left, top, 1.0f / cell, middle};
        for (u32 row = 0; row < SHADOW_CELLS; ++row)
            for (u32 column = 0; column < SHADOW_CELLS; column += 4) {
                std::array<f32, 4> lit{};
                for (u32 i = 0; i < lit.size(); ++i) {
                    const f32 cover = cover_at(left + (static_cast<f32>(column + i) + 0.5f) * cell,
                                               top + (static_cast<f32>(row) + 0.5f) * cell);
                    lit[i] = 1.0f - m_look->shadows * (1.0f - std::exp(-stopped * cover * cover));
                }
                table.emplace_back(lit[0], lit[1], lit[2], lit[3]);
                sum += lit[0] + lit[1] + lit[2] + lit[3];
            }
        m_shadow_table = {first, sum / static_cast<f32>(SHADOW_CELLS * SHADOW_CELLS), 0.0f, 0.0f};
    }
} // namespace star::rendering
