#pragma once

#include <array>
#include <variant>
#include <vector>

#include <RmlUi/Core/Vertex.h>

#include "filter.hpp"
#include "region.hpp"
#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/pipeline_state.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    struct Texture;
} // namespace star::graphics

namespace star::ui {
    struct Gradient {
        static constexpr std::size_t MAX_STOPS = 16;

        Vector4 settings{};
        Vector4 shape{};
        std::array<Vector4, MAX_STOPS> colors{};
        std::array<Vector4, MAX_STOPS> stops{};
    };

    struct BoxShadow {
        Vector4 box{};
        Vector4 corners{};
        Vector4 edge{};
        Vector4 edge_corners{};
        Vector4 settings{};
    };

    struct Stamp {
        int picture{-1};
        int look{-1};

        bool operator==(const Stamp&) const = default;
    };

    using Ink = std::variant<Handle<graphics::Texture>, const Gradient*, const BoxShadow*, Stamp>;

    struct Batch {
        Ink ink;
        Region area;
        Region bounds;
        u32 first{0};
        u32 count{0};
        graphics::StencilState stencil{};
        bool is_mask{false};
    };

    struct Look {
        ColorMatrix color{};
        int mask{-1};
        int behind{-1};
        int blend_mode{0};
        bool is_opaque{false};
    };

    struct Picture {
        Region region;
        u32 level{0};
        std::size_t last_step{0};
    };

    struct PaintStep {
        int onto{0};
        std::vector<Batch> batches;
        Region bounds;
    };

    struct BlurStep {
        int from{0};
        int into{0};
        f32 sigma{0.0f};
    };

    using Step = std::variant<PaintStep, BlurStep>;

    struct Frame {
        static constexpr int SCREEN = 0;

        std::vector<Rml::Vertex> vertices;
        std::vector<u32> indices;
        std::vector<Step> steps;
        std::vector<Picture> pictures;
        std::vector<Look> looks;
        Region area;
        bool reads_screen{false};

        void restart(const Region& screen) {
            vertices.clear();
            indices.clear();
            steps.clear();
            looks.clear();
            pictures.assign(1, {.region = screen});
            area = screen;
            reads_screen = false;
        }
    };
} // namespace star::ui
