#include "star/rendering/debug_overlay.hpp"

#include <type_traits>
#include <utility>

#include "star/rendering/debug_renderer.hpp"

namespace star::rendering {
    void DebugOverlay::add(Shape shape, const Style& style) {
        m_items.push_back({std::move(shape), style, m_is_in_fixed_step});
    }

    void DebugOverlay::begin_fixed_step() {
        m_is_in_fixed_step = true;
        std::erase_if(m_items, [](const Item& item) { return item.is_from_fixed_step && item.style.seconds <= 0.0f; });
    }

    void DebugOverlay::begin_frame(const f32 delta_time) {
        m_is_in_fixed_step = false;
        std::erase_if(m_items, [delta_time](Item& item) {
            if (item.style.seconds <= 0.0f)
                return !item.is_from_fixed_step;
            item.style.seconds -= delta_time;
            return item.style.seconds <= 0.0f;
        });
    }

    void DebugOverlay::clear() {
        m_items.clear();
    }

    static void draw_shape(DebugRenderer& debug, const DebugOverlay::Shape& shape, const Color4& color) {
        std::visit(
            [&]<typename T>(const T& drawn) {
                if constexpr (std::is_same_v<T, OverlayLine>) {
                    debug.draw_line(drawn.from, drawn.to, color);
                } else if constexpr (std::is_same_v<T, OverlayBox>) {
                    debug.draw_box(drawn.center, drawn.half_extents, drawn.rotation, color);
                } else if constexpr (std::is_same_v<T, OverlaySphere>) {
                    debug.draw_sphere(drawn.center, drawn.radius, color, 24);
                } else if constexpr (std::is_same_v<T, OverlayCapsule>) {
                    const Vector3 way = drawn.to - drawn.from;
                    const f32 length = way.length();
                    const auto upright = Quaternion::from_euler(radians(-90.0f), 0.0f, 0.0f);
                    const auto rotation =
                        length > 1e-4f ? Quaternion::looking_along(way) * upright : Quaternion::identity();
                    debug.draw_capsule(drawn.from + way * 0.5f, drawn.radius, length * 0.5f, rotation, color);
                } else if constexpr (std::is_same_v<T, OverlayCircle>) {
                    debug.draw_circle(drawn.center, drawn.normal, drawn.radius, color);
                } else if constexpr (std::is_same_v<T, OverlayCone>) {
                    debug.draw_cone(drawn.tip, drawn.direction, drawn.length, drawn.radius, color);
                } else if constexpr (std::is_same_v<T, OverlayArrow>) {
                    debug.draw_arrow(drawn.from, drawn.to, color);
                }
            },
            shape);
    }

    void DebugOverlay::draw(DebugRenderer& debug) const {
        for (const auto& [shape, style, is_from_fixed_step] : m_items) {
            debug.use_layer(style.is_on_top ? DebugLayer::OnTop : DebugLayer::InScene);
            debug.use_fill(style.fill);
            draw_shape(debug, shape, style.color);
        }
        debug.use_fill(0.0f);
        debug.use_layer(DebugLayer::InScene);
    }

    std::vector<DebugOverlay::Label> DebugOverlay::labels() const {
        std::vector<Label> labels;
        for (const auto& item : m_items)
            if (const auto* text = std::get_if<OverlayText>(&item.shape))
                labels.push_back({text->place, item.style.color, text->text});
        return labels;
    }
} // namespace star::rendering
