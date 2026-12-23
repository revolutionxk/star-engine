#include "ui_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ranges>
#include <span>
#include <utility>

#include <RmlUi/Core/Context.h>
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

    void UiRenderer::record(Rml::Context& context, const Screen& screen, Frame& frame) {
        m_recorder.begin(frame, screen);
        context.Render();
        m_recorder.end();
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
        m_recorder.draw(*object<Geometry>(geometry), translation, texture_of(texture));
    }

    Rml::TextureHandle UiRenderer::LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) {
        if (const auto lent = m_lent.find(source); lent != m_lent.end()) {
            dimensions = {static_cast<int>(lent->second.size.x), static_cast<int>(lent->second.size.y)};
            return handle_of(lent->second.texture);
        }
        constexpr std::string_view pixelated = ".pixelated";
        const bool is_pixelated = source.ends_with(pixelated);
        const auto file = is_pixelated ? source.substr(0, source.size() - pixelated.size()) : source;
        std::string bytes;
        if (!Rml::GetFileInterface()->LoadFile(file, bytes))
            return 0;

        const std::span data{reinterpret_cast<const u8*>(bytes.data()), bytes.size()};
        auto image = resources::decode_image(data, resources::TextureUse::Data);
        if (!image) {
            image.error().subject = file;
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
            .is_pixelated = is_pixelated,
            .name = "Interface: " + file,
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
        if (!enable)
            m_recorder.clip_to(std::nullopt);
    }

    void UiRenderer::SetScissorRegion(const Rml::Rectanglei region) {
        m_recorder.clip_to(region);
    }

    void UiRenderer::EnableClipMask(const bool enable) {
        m_recorder.use_mask(enable);
    }

    void UiRenderer::RenderToClipMask(const Rml::ClipMaskOperation operation,
                                      const Rml::CompiledGeometryHandle geometry, const Rml::Vector2f translation) {
        m_recorder.shape_mask(operation, *object<Geometry>(geometry), translation);
    }

    void UiRenderer::SetTransform(const Rml::Matrix4f* transform) {
        m_recorder.transform_by(transform);
    }

    Rml::LayerHandle UiRenderer::PushLayer() {
        return m_recorder.push_layer();
    }

    void UiRenderer::CompositeLayers(const Rml::LayerHandle source, const Rml::LayerHandle destination,
                                     const Rml::BlendMode, const Rml::Span<const Rml::CompiledFilterHandle> filters) {
        std::vector<const Filter*> wanted;
        for (const auto filter : filters)
            wanted.push_back(object<const Filter>(filter));
        m_recorder.composite(source, destination, wanted);
    }

    void UiRenderer::PopLayer() {
        m_recorder.pop_layer();
    }

    Rml::CompiledFilterHandle UiRenderer::SaveLayerAsMaskImage() {
        return reinterpret_cast<Rml::CompiledFilterHandle>(new Filter{m_recorder.keep_as_mask()});
    }

    Rml::CompiledFilterHandle UiRenderer::CompileFilter(const Rml::String& name, const Rml::Dictionary& parameters) {
        const auto filter = make_filter(name, parameters);
        if (!filter)
            STAR_LOG_WARN(LogCategory::Ui, "The filter '{}' is not supported", name);
        return filter ? reinterpret_cast<Rml::CompiledFilterHandle>(new Filter{*filter}) : 0;
    }

    void UiRenderer::ReleaseFilter(const Rml::CompiledFilterHandle filter) {
        delete object<Filter>(filter);
    }

    std::optional<Gradient> UiRenderer::make_gradient(const Rml::String& name, const Rml::Dictionary& parameters) {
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
            return std::nullopt;
        }

        const auto stops = Rml::Get(parameters, "color_stop_list", Rml::ColorStopList{});
        const std::size_t count = std::min(stops.size(), Gradient::MAX_STOPS);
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
        return gradient;
    }

    BoxShadow UiRenderer::make_box_shadow(const Rml::Dictionary& parameters) {
        const auto vector = [&parameters](const char* key) {
            const auto value = Rml::Get(parameters, key, Rml::Vector4f{});
            return Vector4{value.x, value.y, value.z, value.w};
        };
        return {.box = vector("box"),
                .corners = vector("corners"),
                .edge = vector("edge"),
                .edge_corners = vector("edge_corners"),
                .settings = {Rml::Get(parameters, "sigma", 0.0f), Rml::Get(parameters, "inset", false) ? 1.0f : 0.0f,
                             0.0f, 0.0f}};
    }

    Rml::CompiledShaderHandle UiRenderer::CompileShader(const Rml::String& name, const Rml::Dictionary& parameters) {
        if (name == "box-shadow")
            return reinterpret_cast<Rml::CompiledShaderHandle>(new Shader{make_box_shadow(parameters)});
        if (const auto gradient = make_gradient(name, parameters))
            return reinterpret_cast<Rml::CompiledShaderHandle>(new Shader{*gradient});
        STAR_LOG_WARN(LogCategory::Ui, "The decorator '{}' is not supported", name);
        return 0;
    }

    void UiRenderer::RenderShader(const Rml::CompiledShaderHandle shader, const Rml::CompiledGeometryHandle geometry,
                                  const Rml::Vector2f translation, const Rml::TextureHandle) {
        const auto ink = std::visit([](const auto& compiled) -> Ink { return &compiled; }, *object<Shader>(shader));
        m_recorder.draw(*object<Geometry>(geometry), translation, ink);
    }

    void UiRenderer::ReleaseShader(const Rml::CompiledShaderHandle shader) {
        delete object<Shader>(shader);
    }
} // namespace star::ui
