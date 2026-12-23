#pragma once

#include <optional>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/vertex.hpp"
#include "star/math/math.hpp"
#include "star/resources/mesh/morph.hpp"
#include "star/resources/mesh/skin.hpp"

namespace star::graphics {
    struct Buffer;
} // namespace star::graphics

namespace star::resources {
    struct Mesh {
        std::vector<graphics::Vertex> vertices;
        std::vector<u32> indices;
        Skin skin;
        std::vector<Morph> morphs;

        Handle<graphics::Buffer> vertex_buffer;
        Handle<graphics::Buffer> index_buffer;
        Handle<graphics::Buffer> skin_buffer;
        Handle<graphics::Buffer> edge_buffer;
        std::optional<Handle<graphics::Buffer>> outline_buffer;
        AABB bounds{};

        [[nodiscard]] AABB bounding_box() const;
        [[nodiscard]] std::vector<u32> edges() const;
        [[nodiscard]] std::vector<u32> outline() const;

        [[nodiscard]] static Mesh cube(f32 half_size);
        [[nodiscard]] static Mesh sphere(f32 radius, u32 segments, u32 rings);
        [[nodiscard]] static Mesh capsule(f32 radius, f32 half_height, u32 segments, u32 rings);
        [[nodiscard]] static Mesh plane();
    };
} // namespace star::resources
