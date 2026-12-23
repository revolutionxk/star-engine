#include "frame_recorder.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "blur.hpp"

namespace star::ui {
    constexpr f32 FARTHEST = 1.0e6f;

    using graphics::StencilUse;

    static Region region_of(const Rml::Rectanglef& place) {
        const auto whole = [](const f32 value) { return static_cast<int>(std::clamp(value, -FARTHEST, FARTHEST)); };
        return {whole(std::floor(place.Left())), whole(std::floor(place.Top())), whole(std::ceil(place.Right())),
                whole(std::ceil(place.Bottom()))};
    }

    void FrameRecorder::begin(Frame& frame, const Screen& screen) {
        m_frame = &frame;
        m_origin = screen.origin;
        m_scale = screen.scale;
        frame.restart({0, 0, static_cast<int>(std::ceil(screen.size.x * screen.scale)),
                       static_cast<int>(std::ceil(screen.size.y * screen.scale))});
        m_visible = frame.area;
        m_transform.reset();
        m_layers.assign(1, {.picture = Frame::SCREEN});
        m_mask.clear();
        m_mask_value = 0;
        m_uses_mask = false;
    }

    void FrameRecorder::end() {
        flush(m_layers.front());
        m_frame = nullptr;
    }

    void FrameRecorder::draw(const Geometry& geometry, const Rml::Vector2f translation, const Ink& ink) {
        if (!is_out_of_sight(geometry, translation))
            add(m_layers.back(), append(geometry, translation), ink);
    }

    void FrameRecorder::clip_to(const std::optional<Rml::Rectanglei> region) {
        m_visible = m_frame->area;
        if (!region)
            return;
        const auto place = [this](const Rml::Vector2i corner) {
            return Rml::Vector2f{static_cast<f32>(corner.x) - m_origin.x, static_cast<f32>(corner.y) - m_origin.y} *
                   m_scale;
        };
        m_visible = region_of(Rml::Rectanglef::FromCorners(place(region->p0), place(region->p1))).within(m_visible);
    }

    void FrameRecorder::transform_by(const Rml::Matrix4f* transform) {
        m_transform = transform ? std::optional{*transform} : std::nullopt;
    }

    void FrameRecorder::use_mask(const bool uses) {
        m_uses_mask = uses;
    }

    void FrameRecorder::shape_mask(const Rml::ClipMaskOperation operation, const Geometry& geometry,
                                   const Rml::Vector2f translation) {
        ++m_mask_version;
        if (operation == Rml::ClipMaskOperation::Intersect) {
            m_mask.push_back({append(geometry, translation), {StencilUse::Increment, m_mask_value}});
            ++m_mask_value;
            return;
        }
        const bool is_hole = operation == Rml::ClipMaskOperation::SetInverse;
        m_mask.assign(1, {append(geometry, translation), {StencilUse::Replace, static_cast<u8>(is_hole ? 0 : 1)}});
        m_mask_value = 1;
    }

    std::size_t FrameRecorder::push_layer() {
        m_layers.emplace_back();
        return m_layers.size() - 1;
    }

    void FrameRecorder::pop_layer() {
        m_layers.pop_back();
    }

    void FrameRecorder::composite(const std::size_t from, const std::size_t onto,
                                  const std::span<const Filter* const> filters) {
        auto& source = m_layers[from];
        auto& target = m_layers[onto];
        const bool is_screen = source.picture == Frame::SCREEN;
        if (m_visible.is_empty() || (filters.empty() && !is_screen && hand_over(source, target)))
            return;
        if (!is_screen || source.bounds.touches(m_visible))
            flush(source);
        if (source.picture < 0)
            return;
        m_frame->reads_screen |= is_screen;

        const Filter* blending = nullptr;
        std::vector<Sheet> sheets{{.picture = source.picture, .look = {.is_opaque = is_screen}}};
        for (const auto* filter : filters) {
            switch (filter->kind) {
                case Filter::Kind::Color:
                    for (auto& sheet : sheets)
                        sheet.look.color = filter->color.after(sheet.look.color);
                    break;
                case Filter::Kind::Mask:
                    if (filter->picture < 0)
                        return;
                    for (auto& sheet : sheets)
                        sheet.look.mask = filter->picture;
                    break;
                case Filter::Kind::Blend:
                    blending = filter;
                    break;
                case Filter::Kind::Blur:
                    flatten(sheets);
                    if (sheets.empty())
                        return;
                    sheets.front().picture = blurred(sheets.front().picture, filter->sigma * m_scale);
                    break;
                case Filter::Kind::DropShadow: {
                    flatten(sheets);
                    if (sheets.empty())
                        return;
                    auto shadow = sheets.front();
                    shadow.picture = blurred(shadow.picture, filter->sigma * m_scale);
                    shadow.look.color = filter->color.after(shadow.look.color);
                    shadow.offset += filter->offset * m_scale;
                    sheets.insert(sheets.begin(), shadow);
                    break;
                }
            }
        }
        if (blending)
            blend(target, sheets, blending->blend_mode);
        for (const auto& sheet : sheets)
            stamp(target, sheet);
    }

    Filter FrameRecorder::keep_as_mask() {
        auto& layer = m_layers.back();
        flush(layer);
        return {.kind = Filter::Kind::Mask, .picture = layer.picture};
    }

    FrameRecorder::Shape FrameRecorder::append(const Geometry& geometry, const Rml::Vector2f translation) {
        auto& vertices = m_frame->vertices;
        auto& indices = m_frame->indices;
        const auto base = static_cast<u32>(vertices.size());
        Shape shape{static_cast<u32>(indices.size()), static_cast<u32>(geometry.indices.size()), {}};
        auto bounds = Rml::Rectanglef::MakeInvalid();
        for (Rml::Vertex vertex : geometry.vertices) {
            vertex.position += translation;
            if (m_transform) {
                const auto moved = *m_transform * Rml::Vector4f{vertex.position.x, vertex.position.y, 0.0f, 1.0f};
                vertex.position = Rml::Vector2f{moved.x, moved.y} / (moved.w != 0.0f ? moved.w : 1.0f);
            }
            vertex.position = (vertex.position - Rml::Vector2f{m_origin.x, m_origin.y}) * m_scale;
            bounds = bounds.Valid() ? bounds.Join(vertex.position) : Rml::Rectanglef::FromPosition(vertex.position);
            vertices.push_back(vertex);
        }
        for (const int index : geometry.indices)
            indices.push_back(base + static_cast<u32>(index));
        if (bounds.Valid())
            shape.bounds = region_of(bounds);
        return shape;
    }

    FrameRecorder::Shape FrameRecorder::append(const Region& region, const Vector2& offset) {
        auto& vertices = m_frame->vertices;
        auto& indices = m_frame->indices;
        const auto base = static_cast<u32>(vertices.size());
        const Shape shape{static_cast<u32>(indices.size()), 6, region};
        const auto corner = [&](const int x, const int y) {
            const Rml::Vector2f place{static_cast<f32>(x), static_cast<f32>(y)};
            vertices.push_back({place, {255, 255, 255, 255}, place - Rml::Vector2f{offset.x, offset.y}});
        };
        corner(region.left, region.top);
        corner(region.right, region.top);
        corner(region.right, region.bottom);
        corner(region.left, region.bottom);
        for (const u32 index : {0u, 1u, 2u, 0u, 2u, 3u})
            indices.push_back(base + index);
        return shape;
    }

    bool FrameRecorder::is_out_of_sight(const Geometry& geometry, const Rml::Vector2f translation) const {
        if (m_visible.is_empty() || geometry.indices.empty())
            return true;
        if (m_transform)
            return false;
        const auto place = geometry.bounds.Translate(translation - Rml::Vector2f{m_origin.x, m_origin.y});
        return !region_of(Rml::Rectanglef::FromCorners(place.p0 * m_scale, place.p1 * m_scale)).touches(m_visible);
    }

    void FrameRecorder::add(Layer& layer, const Shape& shape, const Ink& ink) {
        const Region seen = shape.bounds.within(m_visible);
        if (seen.is_empty())
            return;
        if (m_uses_mask)
            renew_mask(layer);
        layer.bounds = layer.bounds.joined(seen);

        const graphics::StencilState stencil =
            m_uses_mask ? graphics::StencilState{StencilUse::Test, m_mask_value} : graphics::StencilState{};
        if (!layer.batches.empty()) {
            auto& last = layer.batches.back();
            if (last.first + last.count == shape.first && last.ink == ink && last.area == m_visible &&
                last.stencil == stencil) {
                last.count += shape.count;
                last.bounds = last.bounds.joined(seen);
                return;
            }
        }
        layer.batches.push_back({.ink = ink,
                                 .area = m_visible,
                                 .bounds = seen,
                                 .first = shape.first,
                                 .count = shape.count,
                                 .stencil = stencil});
    }

    void FrameRecorder::renew_mask(Layer& layer) {
        if (layer.mask == m_mask_version || m_mask.empty())
            return;
        layer.mask = m_mask_version;
        const auto& [first, stencil] = m_mask.front();
        const bool is_hole = stencil.value == 0;
        if (is_hole)
            fill_mask(layer, m_frame->area, 1);
        else if (!layer.masked.is_empty())
            fill_mask(layer, layer.masked, 0);
        layer.masked = is_hole ? m_frame->area : first.bounds.within(m_frame->area);
        for (const auto& [shape, state] : m_mask)
            layer.batches.push_back({.ink = Handle<graphics::Texture>{},
                                     .area = m_frame->area,
                                     .bounds = shape.bounds,
                                     .first = shape.first,
                                     .count = shape.count,
                                     .stencil = state,
                                     .is_mask = true});
    }

    void FrameRecorder::fill_mask(Layer& layer, const Region& region, const u8 value) {
        const auto shape = append(region, {});
        layer.batches.push_back({.ink = Handle<graphics::Texture>{},
                                 .area = m_frame->area,
                                 .bounds = region,
                                 .first = shape.first,
                                 .count = shape.count,
                                 .stencil = {StencilUse::Replace, value},
                                 .is_mask = true});
    }

    void FrameRecorder::stamp(Layer& layer, const Sheet& sheet) {
        const auto x = static_cast<int>(std::floor(sheet.offset.x));
        const auto y = static_cast<int>(std::floor(sheet.offset.y));
        const auto& region = m_frame->pictures[static_cast<std::size_t>(sheet.picture)].region;
        const Region seen = region.moved(x, y).grown(sheet.offset == Vector2{} ? 0 : 1).within(m_visible);
        if (seen.is_empty())
            return;
        m_frame->looks.push_back(sheet.look);
        add(layer, append(seen, sheet.offset), Stamp{sheet.picture, static_cast<int>(m_frame->looks.size()) - 1});
    }

    void FrameRecorder::flush(Layer& layer) {
        if (layer.batches.empty())
            return;
        if (layer.picture < 0)
            layer.picture = new_picture({});
        if (layer.picture != Frame::SCREEN) {
            auto& region = m_frame->pictures[static_cast<std::size_t>(layer.picture)].region;
            region = region.joined(layer.bounds.grown(1));
        }
        m_frame->steps.emplace_back(PaintStep{layer.picture, {}, layer.bounds});
        touch(layer.picture);
        for (const auto& batch : layer.batches)
            if (const auto* stamp = std::get_if<Stamp>(&batch.ink)) {
                touch(stamp->picture);
                const auto& look = m_frame->looks[static_cast<std::size_t>(stamp->look)];
                touch(look.mask);
                touch(look.behind);
            }
        std::get<PaintStep>(m_frame->steps.back()).batches = std::exchange(layer.batches, {});
        layer.bounds = {};
        layer.masked = {};
        layer.mask = 0;
    }

    bool FrameRecorder::hand_over(Layer& from, Layer& onto) {
        const bool is_plain =
            from.picture < 0 &&
            std::ranges::all_of(from.batches, [](const Batch& batch) { return batch.stencil.use == StencilUse::None; });
        if (!is_plain)
            return false;
        for (const auto& batch : std::exchange(from.batches, {})) {
            const auto visible = std::exchange(m_visible, batch.area.within(m_visible));
            add(onto, {batch.first, batch.count, batch.bounds}, batch.ink);
            m_visible = visible;
        }
        from.bounds = {};
        return true;
    }

    int FrameRecorder::new_picture(const Region& region, const u32 level) {
        m_frame->pictures.push_back({.region = region, .level = level});
        return static_cast<int>(m_frame->pictures.size()) - 1;
    }

    int FrameRecorder::blurred(const int picture, const f32 sigma) {
        constexpr f32 sharpest = 0.1f;
        if (sigma < sharpest)
            return picture;
        const auto reach = static_cast<int>(std::ceil(sigma * 3.0f));
        const u32 level = blur_level(sigma);
        const auto& source = m_frame->pictures[static_cast<std::size_t>(picture)].region;
        const Region region =
            picture == Frame::SCREEN ? m_visible : source.grown(reach).within(m_frame->area.grown(reach));
        const int into = new_picture(region.aligned(1 << level), level);
        m_frame->steps.emplace_back(BlurStep{picture, into, sigma});
        touch(picture);
        touch(into);
        return into;
    }

    void FrameRecorder::flatten(std::vector<Sheet>& sheets) {
        if (sheets.size() == 1 && sheets.front().look.mask < 0)
            return;
        Layer whole;
        const bool uses_mask = std::exchange(m_uses_mask, false);
        for (const auto& sheet : sheets)
            stamp(whole, sheet);
        m_uses_mask = uses_mask;
        flush(whole);
        sheets.clear();
        if (whole.picture >= 0)
            sheets.push_back({.picture = whole.picture});
    }

    void FrameRecorder::blend(Layer& target, std::vector<Sheet>& sheets, const int mode) {
        if (sheets.size() > 1)
            flatten(sheets);
        if (target.bounds.touches(m_visible))
            flush(target);
        if (sheets.empty() || target.picture < 0)
            return;
        m_frame->reads_screen |= target.picture == Frame::SCREEN;
        sheets.front().look.behind = target.picture;
        sheets.front().look.blend_mode = mode;
    }

    void FrameRecorder::touch(const int picture) {
        if (picture >= 0)
            m_frame->pictures[static_cast<std::size_t>(picture)].last_step = m_frame->steps.size() - 1;
    }
} // namespace star::ui
