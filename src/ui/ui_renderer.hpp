#pragma once

#include <map>
#include <optional>
#include <string>
#include <variant>

#include <RmlUi/Core/RenderInterface.h>

#include "painting/frame_recorder.hpp"
#include "star/core/handle.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::ui {
    class UiRenderer final : public Rml::RenderInterface {
      public:
        explicit UiRenderer(graphics::Device& device) : m_device(device) {}

        void record(Rml::Context& context, const Screen& screen, Frame& frame);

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

        Rml::LayerHandle PushLayer() override;
        void CompositeLayers(Rml::LayerHandle source, Rml::LayerHandle destination, Rml::BlendMode blend_mode,
                             Rml::Span<const Rml::CompiledFilterHandle> filters) override;
        void PopLayer() override;
        Rml::CompiledFilterHandle SaveLayerAsMaskImage() override;

        Rml::CompiledFilterHandle CompileFilter(const Rml::String& name, const Rml::Dictionary& parameters) override;
        void ReleaseFilter(Rml::CompiledFilterHandle filter) override;

      private:
        struct Lent {
            Handle<graphics::Texture> texture;
            Vector2 size;
        };

        using Shader = std::variant<Gradient, BoxShadow>;

        [[nodiscard]] static std::optional<Gradient> make_gradient(const Rml::String& name,
                                                                   const Rml::Dictionary& parameters);
        [[nodiscard]] static BoxShadow make_box_shadow(const Rml::Dictionary& parameters);

        graphics::Device& m_device;
        FrameRecorder m_recorder;
        std::map<std::string, Lent> m_lent;
    };
} // namespace star::ui
