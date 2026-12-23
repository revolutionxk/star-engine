#include "star/rendering/debug_renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

#include "star/core/common.hpp"
#include "star/graphics/device_context.hpp"
#include "star/graphics/pipeline_state.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"
#include "star/resources/shader/shader.hpp"

namespace star::rendering {

    constexpr f32 SEEN_THROUGH = 0.16f;
    constexpr std::size_t MOST_FACE_VERTICES = 180'000;
    constexpr u32 ROUND_SIDES = 24;
    constexpr u32 ROUND_BANDS = 6;
    constexpr u32 CONE_SIDES = 32;
    constexpr u32 LINES_ALONG_CONE = 4;
    constexpr f32 ARROW_HEAD = 0.25f;
    constexpr f32 CORNER_SHARE = 0.25f;
    constexpr f32 INNER_LINES = 0.35f;
    constexpr f32 DARKEST_FACE = 0.45f;

    DebugRenderer::DebugRenderer(resources::ResourceManager& resources)
        : m_resources(resources), m_shader(resources.program(resources::BuiltinShader::Debug)) {
        m_in_scene.lines.reserve(4096);
    }

    u32 DebugRenderer::pack_rgba(const Color4 c) noexcept {
        const auto r = static_cast<u8>(std::clamp(c.x, 0.0f, 1.0f) * 255.0f);
        const auto g = static_cast<u8>(std::clamp(c.y, 0.0f, 1.0f) * 255.0f);
        const auto b = static_cast<u8>(std::clamp(c.z, 0.0f, 1.0f) * 255.0f);
        const auto a = static_cast<u8>(std::clamp(c.w, 0.0f, 1.0f) * 255.0f);
        return static_cast<u32>(r) | (static_cast<u32>(g) << 8) | (static_cast<u32>(b) << 16) |
               (static_cast<u32>(a) << 24);
    }

    void DebugRenderer::push_line(const Vector3 a, const Vector3 b, const u32 color) {
        const auto add = [&](std::vector<DebugVertex>& lines, const u32 tint) {
            lines.push_back({a.x, a.y, a.z, tint});
            lines.push_back({b.x, b.y, b.z, tint});
        };
        if (m_layer != DebugLayer::OnTop)
            add(m_in_scene.lines, color);
        if (m_layer == DebugLayer::OnTop)
            add(m_on_top.lines, color);
        else if (m_layer == DebugLayer::SeenThrough)
            add(m_on_top.lines, (color & 0x00ffffffu) | static_cast<u32>(SEEN_THROUGH * static_cast<f32>(color >> 24))
                                                            << 24);
    }

    void DebugRenderer::draw_line(const Vector3 from, const Vector3 to, const Color4 color) {
        push_line(from, to, pack_rgba(color));
    }

    void DebugRenderer::draw_face(const Vector3 a, const Vector3 b, const Vector3 c, Color4 color) {
        auto& faces = (m_layer == DebugLayer::OnTop ? m_on_top : m_in_scene).faces;
        if (m_fill <= 0.0f || faces.size() >= MOST_FACE_VERTICES)
            return;
        color.a *= m_fill;
        if (m_fill >= 1.0f) {
            const f32 lit = DARKEST_FACE + (1.0f - DARKEST_FACE) * std::abs((b - a).cross(c - a).normalized().y);
            color = {color.r * lit, color.g * lit, color.b * lit, color.a};
        }
        const u32 tint = pack_rgba(color);
        for (const auto& corner : {a, b, c})
            faces.push_back({corner.x, corner.y, corner.z, tint});
    }

    void DebugRenderer::draw_ray(const Vector3 origin, const Vector3 direction, const f32 length, const Color4 color) {
        draw_line(origin, origin + direction.normalized() * length, color);
    }

    void DebugRenderer::draw_aabb(const AABB& aabb, const Color4 color) {
        const u32 c = pack_rgba(color);
        const auto& mn = aabb.min;
        const auto& mx = aabb.max;

        // Bottom face
        push_line({mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, c);
        push_line({mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, c);
        push_line({mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z}, c);
        push_line({mn.x, mn.y, mx.z}, {mn.x, mn.y, mn.z}, c);
        // Top face
        push_line({mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, c);
        push_line({mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, c);
        push_line({mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, c);
        push_line({mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z}, c);
        // Vertical edges
        push_line({mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, c);
        push_line({mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, c);
        push_line({mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, c);
        push_line({mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, c);
    }

    void DebugRenderer::draw_box(const Vector3 center, const Vector3 half_extents, const Quaternion rotation,
                                 const Color4 color) {
        const u32 c = pack_rgba(color);

        const Vector3 he = half_extents;
        const Vector3 corners[8] = {
            center + rotation * Vector3{-he.x, -he.y, -he.z}, center + rotation * Vector3{+he.x, -he.y, -he.z},
            center + rotation * Vector3{+he.x, -he.y, +he.z}, center + rotation * Vector3{-he.x, -he.y, +he.z},
            center + rotation * Vector3{-he.x, +he.y, -he.z}, center + rotation * Vector3{+he.x, +he.y, -he.z},
            center + rotation * Vector3{+he.x, +he.y, +he.z}, center + rotation * Vector3{-he.x, +he.y, +he.z},
        };

        for (u32 i = 0; i < 4; ++i) {
            push_line(corners[i], corners[(i + 1) % 4], c);
            push_line(corners[i + 4], corners[(i + 1) % 4 + 4], c);
            push_line(corners[i], corners[i + 4], c);
        }
        for (const auto& [a, b, d, e] :
             {std::array{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}) {
            draw_face(corners[a], corners[b], corners[d], color);
            draw_face(corners[a], corners[d], corners[e], color);
        }
    }

    void DebugRenderer::fill_round(const Vector3 center, const f32 radius, const f32 half_height,
                                   const Quaternion rotation, const Color4 color) {
        constexpr f32 PI = std::numbers::pi_v<f32>;
        if (m_fill <= 0.0f)
            return;
        const f32 inside = std::cos(PI / ROUND_SIDES);
        const f32 outer = radius / (inside * inside);
        std::array<std::array<Vector3, ROUND_SIDES>, (ROUND_BANDS + 1) * 2> rings;
        for (u32 ring = 0; ring < rings.size(); ++ring) {
            const bool is_upper = ring > ROUND_BANDS;
            const f32 rise = static_cast<f32>(is_upper ? ring - 1 : ring) / (ROUND_BANDS * 2) * PI - PI * 0.5f;
            const f32 y = std::sin(rise) * outer + (is_upper ? half_height : -half_height);
            for (u32 side = 0; side < ROUND_SIDES; ++side) {
                const f32 turn = static_cast<f32>(side) / ROUND_SIDES * 2.0f * PI;
                const f32 reach = std::cos(rise) * outer;
                rings[ring][side] = center + rotation * Vector3{std::cos(turn) * reach, y, std::sin(turn) * reach};
            }
        }
        for (u32 ring = 0; ring + 1 < rings.size(); ++ring) {
            if (ring == ROUND_BANDS && half_height <= 0.0f)
                continue;
            const auto& low = rings[ring];
            const auto& high = rings[ring + 1];
            for (u32 side = 0; side < ROUND_SIDES; ++side) {
                const u32 next = (side + 1) % ROUND_SIDES;
                draw_face(low[side], low[next], high[next], color);
                draw_face(low[side], high[next], high[side], color);
            }
        }
    }

    void DebugRenderer::draw_sphere(const Vector3 center, const f32 radius, const Color4 color, const u32 segments) {
        fill_round(center, radius, 0.0f, Quaternion::identity(), color);
        const u32 c = pack_rgba(color);
        const f32 step = 2.0f * std::numbers::pi_v<f32> / static_cast<f32>(segments);

        for (u32 i = 0; i < segments; ++i) {
            const f32 a0 = static_cast<f32>(i) * step;
            const f32 a1 = a0 + step;
            const f32 c0 = std::cos(a0) * radius, s0 = std::sin(a0) * radius;
            const f32 c1 = std::cos(a1) * radius, s1 = std::sin(a1) * radius;

            push_line({center.x + c0, center.y + s0, center.z}, {center.x + c1, center.y + s1, center.z}, c);
            push_line({center.x + c0, center.y, center.z + s0}, {center.x + c1, center.y, center.z + s1}, c);
            push_line({center.x, center.y + c0, center.z + s0}, {center.x, center.y + c1, center.z + s1}, c);
        }
    }

    void DebugRenderer::draw_capsule(const Vector3 center, const f32 radius, const f32 half_height,
                                     const Quaternion rotation, const Color4 color, const u32 segments) {
        fill_round(center, radius, half_height, rotation, color);
        const u32 c = pack_rgba(color);
        const f32 step = 2.0f * std::numbers::pi_v<f32> / static_cast<f32>(segments);
        const auto at = [&](const f32 x, const f32 y, const f32 z) { return center + rotation * Vector3{x, y, z}; };
        for (u32 i = 0; i < segments; ++i) {
            const f32 from = static_cast<f32>(i) * step;
            const f32 c0 = std::cos(from) * radius, s0 = std::sin(from) * radius;
            const f32 c1 = std::cos(from + step) * radius, s1 = std::sin(from + step) * radius;
            const f32 cap = i < segments / 2 ? half_height : -half_height;
            for (const f32 end : {half_height, -half_height})
                push_line(at(c0, end, s0), at(c1, end, s1), c);
            push_line(at(c0, s0 + cap, 0.0f), at(c1, s1 + cap, 0.0f), c);
            push_line(at(0.0f, s0 + cap, c0), at(0.0f, s1 + cap, c1), c);
        }
        for (const auto& [x, z] : {std::pair{radius, 0.0f}, {-radius, 0.0f}, {0.0f, radius}, {0.0f, -radius}})
            push_line(at(x, half_height, z), at(x, -half_height, z), c);
    }

    static std::pair<Vector3, Vector3> across(const Vector3& way) {
        const Vector3 side = way.cross(std::abs(way.y) < 0.99f ? Vector3::up() : Vector3::right()).normalized();
        return {side, way.cross(side)};
    }

    static Vector3 around(const Vector3& center, const std::pair<Vector3, Vector3>& axes, const f32 radius,
                          const u32 step, const u32 steps) {
        const f32 turn = static_cast<f32>(step % steps) / static_cast<f32>(steps) * 2.0f * std::numbers::pi_v<f32>;
        return center + axes.first * (std::cos(turn) * radius) + axes.second * (std::sin(turn) * radius);
    }

    void DebugRenderer::draw_circle(const Vector3 center, const Vector3 normal, const f32 radius, const Color4 color,
                                    const u32 segments) {
        const auto axes = across(normal.normalized());
        const u32 c = pack_rgba(color);
        for (u32 i = 0; i < segments; ++i) {
            const auto from = around(center, axes, radius, i, segments);
            const auto to = around(center, axes, radius, i + 1, segments);
            push_line(from, to, c);
            draw_face(center, from, to, color);
        }
    }

    void DebugRenderer::draw_cone(const Vector3 tip, const Vector3 direction, const f32 length, const f32 radius,
                                  const Color4 color) {
        const auto way = direction.normalized();
        const auto base = tip + way * length;
        const auto axes = across(way);
        const u32 c = pack_rgba(color);
        for (u32 i = 0; i < CONE_SIDES; ++i) {
            const auto from = around(base, axes, radius, i, CONE_SIDES);
            const auto to = around(base, axes, radius, i + 1, CONE_SIDES);
            push_line(from, to, c);
            if (i % (CONE_SIDES / LINES_ALONG_CONE) == 0)
                push_line(tip, from, c);
            draw_face(tip, from, to, color);
        }
    }

    void DebugRenderer::draw_arrow(const Vector3 from, const Vector3 to, const Color4 color) {
        const Vector3 way = to - from;
        const f32 length = way.length();
        if (length < 1e-4f)
            return;
        const f32 head = std::min(length * 0.4f, ARROW_HEAD);
        draw_line(from, to - way * (head / length), color);
        const f32 fill = std::exchange(m_fill, 1.0f);
        draw_cone(to, -way, head, head * 0.35f, color);
        m_fill = fill;
    }

    void DebugRenderer::draw_corners(const Vector3 center, const Vector3 half_extents, const Quaternion rotation,
                                     const Color4 color) {
        const u32 c = pack_rgba(color);
        for (u32 corner = 0; corner < 8; ++corner) {
            const Vector3 way{corner & 1 ? 1.0f : -1.0f, corner & 2 ? 1.0f : -1.0f, corner & 4 ? 1.0f : -1.0f};
            const Vector3 at = way * half_extents;
            for (const auto& axis : {Vector3{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}})
                push_line(center + rotation * at, center + rotation * (at - at * axis * (2.0f * CORNER_SHARE)), c);
        }
    }

    void DebugRenderer::draw_silhouette(const Vector3 center, const f32 radius, const Vector3 eye, const Color4 color) {
        const Vector3 way = eye - center;
        const f32 away = way.length();
        const bool is_inside = away <= radius;
        const f32 fill = std::exchange(m_fill, 0.0f);
        draw_sphere(center, radius, {color.r, color.g, color.b, is_inside ? color.a : color.a * INNER_LINES}, 48);
        if (!is_inside) {
            const f32 share = radius / away;
            draw_circle(center + way * (share * share), way, radius * std::sqrt(1.0f - share * share), color, 64);
        }
        m_fill = fill;
        fill_round(center, radius, 0.0f, Quaternion::identity(), color);
    }

    void DebugRenderer::draw_mesh(const Handle<resources::Mesh> mesh, const Matrix4& place, const Color4 color) {
        m_solids.push_back({mesh, place, color, m_layer, m_fill});
    }

    void DebugRenderer::draw_frustum(const Matrix4& view_proj, const Color4 color) {
        const u32 c = pack_rgba(color);
        const Matrix4 inv = view_proj.inversed();

        // 8 NDC corners (OpenGL: z in [-1, 1])
        // 0-3: near, 4-7: far
        const Vector3 ndc[8] = {
            {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1},
        };

        Vector3 corners[8];
        for (int i = 0; i < 8; ++i)
            corners[i] = inv.transform_point(ndc[i]);

        // Near face
        for (int i = 0; i < 4; ++i)
            push_line(corners[i], corners[(i + 1) % 4], c);
        // Far face
        for (int i = 4; i < 8; ++i)
            push_line(corners[i], corners[4 + (i - 4 + 1) % 4], c);
        // Connecting edges
        for (int i = 0; i < 4; ++i)
            push_line(corners[i], corners[i + 4], c);
    }

    void DebugRenderer::draw_axis(const Vector3 pos, const Quaternion rotation, const f32 size) {
        push_line(pos, pos + rotation * Vector3{size, 0, 0}, pack_rgba({1, 0, 0, 1})); // X — red
        push_line(pos, pos + rotation * Vector3{0, size, 0}, pack_rgba({0, 1, 0, 1})); // Y — green
        push_line(pos, pos + rotation * Vector3{0, 0, size}, pack_rgba({0, 0, 1, 1})); // Z — blue
    }

    static graphics::PipelineState state_of(const bool is_on_top, const bool is_face) {
        return {.blend_mode = graphics::BlendMode::AlphaBlend,
                .cull = graphics::CullMode::None,
                .depth_test = is_on_top ? graphics::DepthTest::Always : graphics::DepthTest::LessEqual,
                .primitive = is_face ? graphics::PrimitiveType::Triangles : graphics::PrimitiveType::Lines,
                .depth_write = false};
    }

    void DebugRenderer::draw_vertices(const Target& target, const std::vector<DebugVertex>& vertices,
                                      const graphics::PipelineState& state) const {
        if (vertices.empty())
            return;
        target.before_each();
        target.gpu.set_pipeline_state(state);
        target.gpu.set_transform(Matrix4::identity());
        target.gpu.set_transient_vertex_buffer(0, vertices.data(), static_cast<u32>(vertices.size()),
                                               graphics::VertexLayoutType::Debug);
        target.gpu.submit(target.view_id, m_shader);
    }

    void DebugRenderer::draw_solid(const Target& target, const Solid& solid, const Color4& color,
                                   const Handle<graphics::Buffer> indices, const graphics::PipelineState& state) const {
        const auto* mesh = m_resources.get(solid.mesh);
        if (!mesh || !indices.is_valid())
            return;
        target.before_each();
        target.gpu.set_pipeline_state(state);
        target.gpu.set_transform(solid.place);
        target.gpu.set_uniform(m_solid_color, &color);
        target.gpu.set_vertex_buffer(0, mesh->vertex_buffer);
        target.gpu.set_index_buffer(indices);
        target.gpu.submit(target.view_id, m_resources.program(resources::BuiltinShader::DebugSolid));
    }

    void DebugRenderer::draw(const Target& target) {
        if (!m_shader.is_valid())
            return;
        if (!m_solid_color.is_valid())
            m_solid_color = target.gpu.uniform("u_solidColor", graphics::UniformType::Vec4);
        target.gpu.keep_draw_order(target.view_id, true);
        for (const bool is_on_top : {false, true}) {
            const auto& shapes = is_on_top ? m_on_top : m_in_scene;
            const auto faces = state_of(is_on_top, true);
            draw_vertices(target, shapes.faces, faces);
            for (const auto& solid : m_solids)
                if (solid.fill > 0.0f && is_on_top == (solid.layer == DebugLayer::OnTop))
                    if (const auto* mesh = m_resources.get(solid.mesh))
                        draw_solid(target, solid, {solid.color.r, solid.color.g, solid.color.b, solid.fill},
                                   mesh->index_buffer, faces);

            const auto lines = state_of(is_on_top, false);
            draw_vertices(target, shapes.lines, lines);
            for (const auto& solid : m_solids) {
                if (solid.layer == (is_on_top ? DebugLayer::InScene : DebugLayer::OnTop))
                    continue;
                auto color = solid.color;
                if (is_on_top && solid.layer == DebugLayer::SeenThrough)
                    color.a = SEEN_THROUGH;
                draw_solid(target, solid, color, m_resources.outline_of(solid.mesh), lines);
            }
        }
    }

    void DebugRenderer::clear() {
        for (auto* shapes : {&m_in_scene, &m_on_top}) {
            shapes->faces.clear();
            shapes->lines.clear();
        }
        m_solids.clear();
        m_grid.reset();
        m_layer = DebugLayer::InScene;
        m_fill = 0.0f;
    }

} // namespace star::rendering
