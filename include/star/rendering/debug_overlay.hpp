#pragma once

#include <string>
#include <variant>
#include <vector>

#include "star/math/math.hpp"

namespace star::rendering {
    class DebugRenderer;

    struct OverlayLine {
        Vector3 from;
        Vector3 to;
    };

    struct OverlayBox {
        Vector3 center;
        Vector3 half_extents;
        Quaternion rotation;
    };

    struct OverlaySphere {
        Vector3 center;
        f32 radius{0.5f};
    };

    struct OverlayCapsule {
        Vector3 from;
        Vector3 to;
        f32 radius{0.5f};
    };

    struct OverlayCircle {
        Vector3 center;
        Vector3 normal;
        f32 radius{0.5f};
    };

    struct OverlayCone {
        Vector3 tip;
        Vector3 direction;
        f32 length{1.0f};
        f32 radius{0.5f};
    };

    struct OverlayArrow {
        Vector3 from;
        Vector3 to;
    };

    struct OverlayText {
        Vector3 place;
        std::string text;
    };

    class DebugOverlay {
      public:
        struct Style {
            Color4 color{1.0f, 1.0f, 1.0f, 1.0f};
            f32 seconds{0.0f};
            f32 fill{0.0f};
            bool is_on_top{false};
        };

        struct Label {
            Vector3 place;
            Color4 color;
            std::string text;
        };

        using Shape = std::variant<OverlayLine, OverlayBox, OverlaySphere, OverlayCapsule, OverlayCircle, OverlayCone,
                                   OverlayArrow, OverlayText>;

        void add(Shape shape, const Style& style);
        void begin_fixed_step();
        void begin_frame(f32 delta_time);
        void clear();

        void draw(DebugRenderer& debug) const;
        [[nodiscard]] std::vector<Label> labels() const;

      private:
        struct Item {
            Shape shape;
            Style style;
            bool is_from_fixed_step{false};
        };

        std::vector<Item> m_items;
        bool m_is_in_fixed_step{false};
    };
} // namespace star::rendering
