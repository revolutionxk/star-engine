#pragma once

#include <optional>
#include <span>
#include <vector>

#include <RmlUi/Core/RenderInterface.h>

#include "frame.hpp"
#include "star/ui/screen.hpp"

namespace star::ui {
    struct Geometry {
        std::vector<Rml::Vertex> vertices;
        std::vector<int> indices;
        Rml::Rectanglef bounds;
    };

    class FrameRecorder {
      public:
        void begin(Frame& frame, const Screen& screen);
        void end();

        void draw(const Geometry& geometry, Rml::Vector2f translation, const Ink& ink);

        void clip_to(std::optional<Rml::Rectanglei> region);
        void transform_by(const Rml::Matrix4f* transform);
        void use_mask(bool uses);
        void shape_mask(Rml::ClipMaskOperation operation, const Geometry& geometry, Rml::Vector2f translation);

        std::size_t push_layer();
        void pop_layer();
        void composite(std::size_t from, std::size_t onto, std::span<const Filter* const> filters);
        [[nodiscard]] Filter keep_as_mask();

      private:
        struct Shape {
            u32 first{0};
            u32 count{0};
            Region bounds;
        };

        struct MaskShape {
            Shape shape;
            graphics::StencilState stencil;
        };

        struct Layer {
            int picture{-1};
            std::vector<Batch> batches;
            Region bounds;
            Region masked;
            u32 mask{0};
        };

        struct Sheet {
            int picture{-1};
            Look look{};
            Vector2 offset{};
        };

        [[nodiscard]] Shape append(const Geometry& geometry, Rml::Vector2f translation);
        [[nodiscard]] Shape append(const Region& region, const Vector2& offset);
        [[nodiscard]] bool is_out_of_sight(const Geometry& geometry, Rml::Vector2f translation) const;
        void add(Layer& layer, const Shape& shape, const Ink& ink);
        void renew_mask(Layer& layer);
        void fill_mask(Layer& layer, const Region& region, u8 value);
        void stamp(Layer& layer, const Sheet& sheet);
        void flush(Layer& layer);
        [[nodiscard]] bool hand_over(Layer& from, Layer& onto);

        [[nodiscard]] int new_picture(const Region& region, u32 level = 0);
        [[nodiscard]] int blurred(int picture, f32 sigma);
        void flatten(std::vector<Sheet>& sheets);
        void blend(Layer& target, std::vector<Sheet>& sheets, int mode);
        void touch(int picture);

        Frame* m_frame{nullptr};
        Vector2 m_origin{};
        f32 m_scale{1.0f};
        Region m_visible;
        std::optional<Rml::Matrix4f> m_transform;

        std::vector<Layer> m_layers;
        std::vector<MaskShape> m_mask;
        u32 m_mask_version{0};
        u8 m_mask_value{0};
        bool m_uses_mask{false};
    };
} // namespace star::ui
