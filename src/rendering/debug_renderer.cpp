#include "star/rendering/debug_renderer.hpp"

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

    DebugRenderer::DebugRenderer(resources::ResourceManager& resources)
        : m_resources(resources), m_shader(resources.program(resources::BuiltinShader::Debug)) {
        m_in_scene.reserve(4096);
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
            add(m_in_scene, color);
        if (m_layer == DebugLayer::OnTop)
            add(m_on_top, color);
        else if (m_layer == DebugLayer::SeenThrough)
            add(m_on_top, (color & 0x00ffffffu) | static_cast<u32>(SEEN_THROUGH * 255.0f) << 24);
    }

    void DebugRenderer::draw_line(const Vector3 from, const Vector3 to, const Color4 color) {
        push_line(from, to, pack_rgba(color));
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

        // 8 corners of the unit box, scaled and rotated
        const Vector3 he = half_extents;
        const Vector3 corners[8] = {
            center + rotation * Vector3{-he.x, -he.y, -he.z}, center + rotation * Vector3{+he.x, -he.y, -he.z},
            center + rotation * Vector3{+he.x, -he.y, +he.z}, center + rotation * Vector3{-he.x, -he.y, +he.z},
            center + rotation * Vector3{-he.x, +he.y, -he.z}, center + rotation * Vector3{+he.x, +he.y, -he.z},
            center + rotation * Vector3{+he.x, +he.y, +he.z}, center + rotation * Vector3{-he.x, +he.y, +he.z},
        };

        // Bottom face
        push_line(corners[0], corners[1], c);
        push_line(corners[1], corners[2], c);
        push_line(corners[2], corners[3], c);
        push_line(corners[3], corners[0], c);
        // Top face
        push_line(corners[4], corners[5], c);
        push_line(corners[5], corners[6], c);
        push_line(corners[6], corners[7], c);
        push_line(corners[7], corners[4], c);
        // Verticals
        push_line(corners[0], corners[4], c);
        push_line(corners[1], corners[5], c);
        push_line(corners[2], corners[6], c);
        push_line(corners[3], corners[7], c);
    }

    void DebugRenderer::draw_sphere(const Vector3 center, const f32 radius, const Color4 color, const u32 segments) {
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

    void DebugRenderer::draw_edges(const Handle<resources::Mesh> mesh, const Matrix4& place, const Color4 color) {
        m_edges.push_back({mesh, place, color, m_layer});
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

    static graphics::PipelineState line_state(const bool is_on_top) {
        return {.blend_mode = is_on_top ? graphics::BlendMode::AlphaBlend : graphics::BlendMode::Opaque,
                .cull = graphics::CullMode::None,
                .depth_test = is_on_top ? graphics::DepthTest::Always : graphics::DepthTest::LessEqual,
                .primitive = graphics::PrimitiveType::Lines,
                .depth_write = false};
    }

    void DebugRenderer::draw_lines(const Target& target, const std::vector<DebugVertex>& lines,
                                   const bool is_on_top) const {
        if (lines.empty())
            return;
        target.before_each();
        target.gpu.set_pipeline_state(line_state(is_on_top));
        target.gpu.set_transform(Matrix4::identity());
        target.gpu.set_transient_vertex_buffer(0, lines.data(), static_cast<u32>(lines.size()),
                                               graphics::VertexLayoutType::Debug);
        target.gpu.submit(target.view_id, m_shader);
    }

    void DebugRenderer::draw_mesh_edges(const Target& target, const Edges& edges, const bool is_on_top) {
        const auto* mesh = m_resources.get(edges.mesh);
        const auto buffer = m_resources.edges_of(edges.mesh);
        if (!mesh || !buffer.is_valid())
            return;
        auto color = edges.color;
        if (is_on_top && edges.layer == DebugLayer::SeenThrough)
            color.a = SEEN_THROUGH;
        target.before_each();
        target.gpu.set_pipeline_state(line_state(is_on_top));
        target.gpu.set_transform(edges.place);
        target.gpu.set_uniform(m_edge_color, &color);
        target.gpu.set_vertex_buffer(0, mesh->vertex_buffer);
        target.gpu.set_index_buffer(buffer);
        target.gpu.submit(target.view_id, m_resources.program(resources::BuiltinShader::DebugEdges));
    }

    void DebugRenderer::draw(const Target& target) {
        if (!m_shader.is_valid())
            return;
        if (!m_edge_color.is_valid())
            m_edge_color = target.gpu.uniform("u_edgeColor", graphics::UniformType::Vec4);
        target.gpu.keep_draw_order(target.view_id, true);
        for (const bool is_on_top : {false, true}) {
            draw_lines(target, is_on_top ? m_on_top : m_in_scene, is_on_top);
            for (const auto& edges : m_edges)
                if (edges.layer != (is_on_top ? DebugLayer::InScene : DebugLayer::OnTop))
                    draw_mesh_edges(target, edges, is_on_top);
        }
    }

    void DebugRenderer::clear() {
        m_in_scene.clear();
        m_on_top.clear();
        m_edges.clear();
        m_grid.reset();
        m_layer = DebugLayer::InScene;
    }

} // namespace star::rendering
