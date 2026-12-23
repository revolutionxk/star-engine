#include "ui_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ranges>
#include <span>
#include <utility>

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DecorationTypes.h>
#include <RmlUi/Core/Dictionary.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Math.h>

#include "star/core/logger.hpp"
#include "star/graphics/device.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/texture/image.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::ui {
    static_assert(sizeof(Rml::Vertex) == 20 && offsetof(Rml::Vertex, colour) == 8 &&
                  offsetof(Rml::Vertex, tex_coord) == 12);

    template<typename T>
    static T* object(const std::uintptr_t handle) {
        return reinterpret_cast<T*>(handle);
    }

    static Handle<graphics::Texture> texture_of(const Rml::TextureHandle handle) {
        return handle ? Handle<graphics::Texture>{static_cast<u32>(handle - 1), 0} : Handle<graphics::Texture>{};
    }

    static Rml::TextureHandle handle_of(const Handle<graphics::Texture> texture) {
        return texture.is_valid() ? static_cast<Rml::TextureHandle>(texture.id) + 1 : 0;
    }

    static void premultiply(std::vector<u8>& pixels) {
        for (std::size_t i = 0; i + 3 < pixels.size(); i += 4)
            for (std::size_t channel = 0; channel < 3; ++channel)
                pixels[i + channel] = static_cast<u8>(pixels[i + channel] * pixels[i + 3] / 255);
    }

    UiRenderer::UiRenderer(graphics::Device& device, resources::ResourceManager& resources)
        : m_device(device), m_resources(resources) {
        constexpr u32 white = 0xffffffff;
        m_white = m_device.create_texture(
            {.width = 1, .height = 1, .initial_data = &white, .size_in_bytes = 4, .name = "White"});
    }

    UiRenderer::~UiRenderer() {
        m_device.destroy_texture(m_white);
    }

    void UiRenderer::begin(graphics::DeviceContext& gpu, const u32 view_id, const Screen& screen) {
        m_gpu = &gpu;
        m_view_id = view_id;
        m_screen = Rml::Rectanglei::FromPositionSize(
            {static_cast<int>(screen.origin.x), static_cast<int>(screen.origin.y)},
            {static_cast<int>(std::ceil(screen.size.x)), static_cast<int>(std::ceil(screen.size.y))});
        m_scale = screen.scale;
        m_scissor.reset();
        m_transform.reset();
        m_clips = false;
        m_clip_value = 0;
        m_texture = {};

        if (!m_s_src.is_valid()) {
            m_s_src = gpu.uniform("s_src", graphics::UniformType::Sampler);
            m_gradient = gpu.uniform("u_gradient", graphics::UniformType::Vec4);
            m_gradient_shape = gpu.uniform("u_gradientShape", graphics::UniformType::Vec4);
            m_gradient_colors = gpu.uniform("u_gradientColors", graphics::UniformType::Vec4, MAX_STOPS);
            m_gradient_stops = gpu.uniform("u_gradientStops", graphics::UniformType::Vec4, MAX_STOPS);
        }

        Matrix4 projection = Matrix4::identity();
        projection(0, 0) = 2.0f / screen.size.x;
        projection(1, 1) = -2.0f / screen.size.y;
        projection(3, 0) = -1.0f - screen.origin.x * projection(0, 0);
        projection(3, 1) = 1.0f - screen.origin.y * projection(1, 1);
        gpu.set_view_transform(view_id, Matrix4::identity(), projection);
    }

    void UiRenderer::end() {
        flush();
        m_gpu = nullptr;
    }

    Rml::CompiledGeometryHandle UiRenderer::CompileGeometry(const Rml::Span<const Rml::Vertex> vertices,
                                                            const Rml::Span<const int> indices) {
        auto* geometry = new Geometry{{vertices.begin(), vertices.end()}, {indices.begin(), indices.end()}, {}};
        if (!vertices.empty())
            geometry->bounds = Rml::Rectanglef::FromPosition(vertices[0].position);
        for (const auto& vertex : vertices)
            geometry->bounds = geometry->bounds.Join(vertex.position);
        return reinterpret_cast<Rml::CompiledGeometryHandle>(geometry);
    }

    void UiRenderer::ReleaseGeometry(const Rml::CompiledGeometryHandle geometry) {
        delete object<Geometry>(geometry);
    }

    void UiRenderer::RenderGeometry(const Rml::CompiledGeometryHandle geometry, const Rml::Vector2f translation,
                                    const Rml::TextureHandle texture) {
        if (is_out_of_sight(*object<Geometry>(geometry), translation))
            return;
        use(texture ? texture_of(texture) : m_white);
        append(*object<Geometry>(geometry), translation);
    }

    void UiRenderer::append(const Geometry& geometry, const Rml::Vector2f translation) {
        const int first = static_cast<int>(m_vertices.size());
        for (Rml::Vertex vertex : geometry.vertices) {
            vertex.position += translation;
            if (m_transform) {
                const auto moved = *m_transform * Rml::Vector4f{vertex.position.x, vertex.position.y, 0.0f, 1.0f};
                vertex.position = Rml::Vector2f{moved.x, moved.y} / (moved.w != 0.0f ? moved.w : 1.0f);
            }
            m_vertices.push_back(vertex);
        }
        for (const int index : geometry.indices)
            m_indices.push_back(first + index);
    }

    void UiRenderer::use(const Handle<graphics::Texture> texture) {
        if (texture == m_texture)
            return;
        flush();
        m_texture = texture;
    }

    void UiRenderer::flush() {
        if (m_indices.empty())
            return;
        m_gpu->set_texture(m_s_src, 0, m_texture);
        submit(m_resources.program(resources::BuiltinShader::Ui), pipeline());
    }

    void UiRenderer::submit(const Handle<graphics::Shader> shader, const graphics::PipelineState& state) {
        const auto area = m_scissor.value_or(m_screen).Intersect(m_screen);
        if (area.Valid()) {
            const auto pixel = [this](const int value) { return static_cast<u16>(static_cast<f32>(value) * m_scale); };
            m_gpu->set_scissor(pixel(area.Left() - m_screen.Left()), pixel(area.Top() - m_screen.Top()),
                               pixel(area.Width()), pixel(area.Height()));
            m_gpu->set_pipeline_state(state);
            m_gpu->set_transient_vertex_buffer(0, m_vertices.data(), static_cast<u32>(m_vertices.size()),
                                               graphics::VertexLayoutType::Ui);
            m_gpu->set_transient_index_buffer(m_indices.data(), static_cast<u32>(m_indices.size()), true);
            m_gpu->submit(m_view_id, shader);
        }
        m_vertices.clear();
        m_indices.clear();
    }

    graphics::PipelineState UiRenderer::pipeline() const {
        return {
            .blend_mode = graphics::BlendMode::Premultiplied,
            .cull = graphics::CullMode::None,
            .depth_test = graphics::DepthTest::None,
            .depth_write = false,
            .stencil = {m_clips ? graphics::StencilUse::Test : graphics::StencilUse::None, m_clip_value},
        };
    }

    bool UiRenderer::is_out_of_sight(const Geometry& geometry, const Rml::Vector2f translation) const {
        if (m_scissor && !m_scissor->Intersect(m_screen).Valid())
            return true;
        const auto place = geometry.bounds.Translate(translation);
        return !m_transform && !place.Intersects(Rml::Rectanglef{m_screen});
    }

    Rml::TextureHandle UiRenderer::LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) {
        if (const auto lent = m_lent.find(source); lent != m_lent.end()) {
            dimensions = {static_cast<int>(lent->second.size.x), static_cast<int>(lent->second.size.y)};
            return handle_of(lent->second.texture);
        }
        std::string bytes;
        if (!Rml::GetFileInterface()->LoadFile(source, bytes))
            return 0;

        const std::span data{reinterpret_cast<const u8*>(bytes.data()), bytes.size()};
        auto image = resources::decode_image(data, resources::TextureUse::Data);
        if (!image) {
            image.error().subject = source;
            STAR_LOG_WARN(LogCategory::Ui, "{}", describe(image.error()));
            return 0;
        }

        premultiply(image->pixels);
        dimensions = {static_cast<int>(image->width), static_cast<int>(image->height)};
        return handle_of(m_device.create_texture({
            .width = image->width,
            .height = image->height,
            .mip_levels = resources::mip_count(image->width, image->height),
            .initial_data = image->pixels.data(),
            .size_in_bytes = image->pixels.size(),
            .name = "Interface: " + source,
        }));
    }

    Rml::TextureHandle UiRenderer::GenerateTexture(const Rml::Span<const Rml::byte> source,
                                                   const Rml::Vector2i dimensions) {
        return handle_of(m_device.create_texture({
            .width = static_cast<u32>(dimensions.x),
            .height = static_cast<u32>(dimensions.y),
            .initial_data = source.data(),
            .size_in_bytes = source.size(),
            .name = "Interface: letters and icons",
        }));
    }

    void UiRenderer::lend(const std::string& source, const Handle<graphics::Texture> texture, const Vector2& size) {
        m_lent[source] = {texture, size};
    }

    void UiRenderer::ReleaseTexture(const Rml::TextureHandle texture) {
        if (std::ranges::contains(m_lent | std::views::values, texture_of(texture), &Lent::texture))
            return;
        m_device.destroy_texture(texture_of(texture));
    }

    void UiRenderer::EnableScissorRegion(const bool enable) {
        if (!enable && m_scissor) {
            flush();
            m_scissor.reset();
        }
    }

    void UiRenderer::SetScissorRegion(const Rml::Rectanglei region) {
        if (m_scissor == region)
            return;
        flush();
        m_scissor = region;
    }

    void UiRenderer::EnableClipMask(const bool enable) {
        if (m_clips == enable)
            return;
        flush();
        m_clips = enable;
    }

    void UiRenderer::RenderToClipMask(const Rml::ClipMaskOperation operation,
                                      const Rml::CompiledGeometryHandle geometry, const Rml::Vector2f translation) {
        flush();
        const auto& shape = *object<Geometry>(geometry);
        if (operation == Rml::ClipMaskOperation::Intersect) {
            draw_clip_mask(shape, translation, {graphics::StencilUse::Increment, m_clip_value});
            ++m_clip_value;
            return;
        }

        const bool inverse = operation == Rml::ClipMaskOperation::SetInverse;
        const auto corner = [this](const int x, const int y) {
            return Rml::Vertex{{static_cast<f32>(x), static_cast<f32>(y)}, {255, 255, 255, 255}, {}};
        };
        const Geometry everything{{corner(m_screen.Left(), m_screen.Top()), corner(m_screen.Right(), m_screen.Top()),
                                   corner(m_screen.Right(), m_screen.Bottom()),
                                   corner(m_screen.Left(), m_screen.Bottom())},
                                  {0, 1, 2, 0, 2, 3},
                                  {}};
        const auto transform = std::exchange(m_transform, std::nullopt);
        draw_clip_mask(everything, {}, {graphics::StencilUse::Replace, static_cast<u8>(inverse ? 1 : 0)});
        m_transform = transform;
        draw_clip_mask(shape, translation, {graphics::StencilUse::Replace, static_cast<u8>(inverse ? 0 : 1)});
        m_clip_value = 1;
    }

    void UiRenderer::draw_clip_mask(const Geometry& geometry, const Rml::Vector2f translation,
                                    const graphics::StencilState stencil) {
        auto state = pipeline();
        state.color_write = false;
        state.stencil = stencil;
        append(geometry, translation);
        m_gpu->set_texture(m_s_src, 0, m_white);
        submit(m_resources.program(resources::BuiltinShader::Ui), state);
    }

    void UiRenderer::SetTransform(const Rml::Matrix4f* transform) {
        m_transform = transform ? std::optional{*transform} : std::nullopt;
    }

    Rml::CompiledShaderHandle UiRenderer::CompileShader(const Rml::String& name, const Rml::Dictionary& parameters) {
        const auto point = [&parameters](const char* key, const Rml::Vector2f fallback) {
            return Rml::Get(parameters, key, fallback);
        };

        Gradient gradient;
        if (name == "linear-gradient") {
            const auto from = point("p0", {});
            const auto along = point("p1", {}) - from;
            gradient.shape = {from.x, from.y, along.x, along.y};
        } else if (name == "radial-gradient") {
            const auto center = point("center", {});
            const auto radius = point("radius", {1.0f, 1.0f});
            gradient.settings.x = 1.0f;
            gradient.shape = {center.x, center.y, 1.0f / radius.x, 1.0f / radius.y};
        } else if (name == "conic-gradient") {
            const auto center = point("center", {});
            const f32 angle = Rml::Get(parameters, "angle", 0.0f);
            gradient.settings.x = 2.0f;
            gradient.shape = {center.x, center.y, std::cos(angle), std::sin(angle)};
        } else {
            STAR_LOG_WARN(LogCategory::Ui, "The decorator '{}' is not supported", name);
            return 0;
        }

        const auto stops = Rml::Get(parameters, "color_stop_list", Rml::ColorStopList{});
        const std::size_t count = std::min(stops.size(), MAX_STOPS);
        for (std::size_t i = 0; i < count; ++i) {
            const auto color = stops[i].color;
            gradient.colors[i] = Vector4{static_cast<f32>(color.red), static_cast<f32>(color.green),
                                         static_cast<f32>(color.blue), static_cast<f32>(color.alpha)} /
                                 255.0f;
            gradient.stops[i].x = stops[i].position.number;
        }
        gradient.settings.y = static_cast<f32>(count);
        gradient.settings.z = Rml::Get(parameters, "repeating", false) ? 1.0f : 0.0f;
        gradient.settings.w = count > 0 ? gradient.stops[count - 1].x : 1.0f;
        return reinterpret_cast<Rml::CompiledShaderHandle>(new Gradient{gradient});
    }

    void UiRenderer::RenderShader(const Rml::CompiledShaderHandle shader, const Rml::CompiledGeometryHandle geometry,
                                  const Rml::Vector2f translation, const Rml::TextureHandle) {
        if (is_out_of_sight(*object<Geometry>(geometry), translation))
            return;
        flush();
        const auto& gradient = *object<Gradient>(shader);
        append(*object<Geometry>(geometry), translation);
        m_gpu->set_uniform(m_gradient, &gradient.settings);
        m_gpu->set_uniform(m_gradient_shape, &gradient.shape);
        m_gpu->set_uniform(m_gradient_colors, gradient.colors.data(), MAX_STOPS);
        m_gpu->set_uniform(m_gradient_stops, gradient.stops.data(), MAX_STOPS);
        submit(m_resources.program(resources::BuiltinShader::UiGradient), pipeline());
    }

    void UiRenderer::ReleaseShader(const Rml::CompiledShaderHandle shader) {
        delete object<Gradient>(shader);
    }
} // namespace star::ui
