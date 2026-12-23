#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <RmlUi/Core/RenderInterface.h>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/ui/screen.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ui {
    class UiRenderer final : public Rml::RenderInterface {
      public:
        UiRenderer(graphics::Device& device, resources::ResourceManager& resources);
        ~UiRenderer() override;

        void begin(graphics::DeviceContext& gpu, u32 view_id, const Screen& screen);
        void end();

        void lend(const std::string& source, Handle<graphics::Texture> texture, const Vector2& size);

        [[nodiscard]] graphics::Device& device() const noexcept {
            return m_device;
        }

        Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices,
                                                    Rml::Span<const int> indices) override;
        void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
                            Rml::TextureHandle texture) override;
        void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override;

        Rml::TextureHandle LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) override;
        Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i dimensions) override;
        void ReleaseTexture(Rml::TextureHandle texture) override;

        void EnableScissorRegion(bool enable) override;
        void SetScissorRegion(Rml::Rectanglei region) override;

        void EnableClipMask(bool enable) override;
        void RenderToClipMask(Rml::ClipMaskOperation operation, Rml::CompiledGeometryHandle geometry,
                              Rml::Vector2f translation) override;

        void SetTransform(const Rml::Matrix4f* transform) override;

        Rml::CompiledShaderHandle CompileShader(const Rml::String& name, const Rml::Dictionary& parameters) override;
        void RenderShader(Rml::CompiledShaderHandle shader, Rml::CompiledGeometryHandle geometry,
                          Rml::Vector2f translation, Rml::TextureHandle texture) override;
        void ReleaseShader(Rml::CompiledShaderHandle shader) override;

      private:
        static constexpr std::size_t MAX_STOPS = 16;

        struct Geometry {
            std::vector<Rml::Vertex> vertices;
            std::vector<int> indices;
            Rml::Rectanglef bounds;
        };

        struct Lent {
            Handle<graphics::Texture> texture;
            Vector2 size;
        };

        struct Gradient {
            Vector4 settings{};
            Vector4 shape{};
            std::array<Vector4, MAX_STOPS> colors{};
            std::array<Vector4, MAX_STOPS> stops{};
        };

        void append(const Geometry& geometry, Rml::Vector2f translation);
        void use(Handle<graphics::Texture> texture);
        void flush();
        void submit(Handle<graphics::Shader> shader, const graphics::PipelineState& state);
        void draw_clip_mask(const Geometry& geometry, Rml::Vector2f translation, graphics::StencilState stencil);
        [[nodiscard]] graphics::PipelineState pipeline() const;
        [[nodiscard]] bool is_out_of_sight(const Geometry& geometry, Rml::Vector2f translation) const;

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        graphics::DeviceContext* m_gpu{nullptr};
        u32 m_view_id{0};
        Rml::Rectanglei m_screen{};
        f32 m_scale{1.0f};

        std::vector<Rml::Vertex> m_vertices;
        std::vector<int> m_indices;
        Handle<graphics::Texture> m_texture;
        Handle<graphics::Texture> m_white;
        std::map<std::string, Lent> m_lent;

        std::optional<Rml::Rectanglei> m_scissor;
        std::optional<Rml::Matrix4f> m_transform;
        bool m_clips{false};
        u8 m_clip_value{0};

        graphics::UniformId m_s_src;
        graphics::UniformId m_gradient;
        graphics::UniformId m_gradient_shape;
        graphics::UniformId m_gradient_colors;
        graphics::UniformId m_gradient_stops;
    };
} // namespace star::ui
