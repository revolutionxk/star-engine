#pragma once
#include <bgfx/bgfx.h>

#include "star/graphics/device_context.hpp"
#include "star/graphics/vertex.hpp"
#include "star/math/math.hpp"

namespace star::graphics {
    inline bgfx::VertexLayout create_standard_vertex_layout() {
        bgfx::VertexLayout layout;
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Tangent, 4, bgfx::AttribType::Float)
            .end();
        return layout;
    }

    inline bgfx::VertexLayout create_corner_vertex_layout() {
        bgfx::VertexLayout layout;
        layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
        return layout;
    }

    inline bgfx::VertexLayout create_skin_vertex_layout() {
        bgfx::VertexLayout layout;
        layout.begin()
            .add(bgfx::Attrib::Indices, 4, bgfx::AttribType::Int16, true)
            .add(bgfx::Attrib::Weight, 4, bgfx::AttribType::Uint8, true)
            .end();
        return layout;
    }

    inline bgfx::VertexLayout create_debug_vertex_layout() {
        bgfx::VertexLayout layout;
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true) // normalised
            .end();
        return layout;
    }

    inline bgfx::VertexLayout create_screen_pos_vertex_layout() {
        bgfx::VertexLayout layout;
        layout.begin().add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float).end();
        return layout;
    }

    inline bgfx::VertexLayout create_ui_vertex_layout() {
        bgfx::VertexLayout layout;
        layout.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .end();
        return layout;
    }

    inline bgfx::VertexLayout vertex_layout(const VertexLayoutType type) {
        switch (type) {
            case VertexLayoutType::Debug:
                return create_debug_vertex_layout();
            case VertexLayoutType::ScreenPos:
                return create_screen_pos_vertex_layout();
            case VertexLayoutType::Ui:
                return create_ui_vertex_layout();
            case VertexLayoutType::Standard:
                break;
        }
        return create_standard_vertex_layout();
    }

    static_assert(sizeof(Vertex) == sizeof(Vector3) * 2 + sizeof(Vector2) + sizeof(Vector4),
                  "Vertex struct size doesn't match layout");
    static_assert(sizeof(SkinVertex) == 12, "SkinVertex struct size doesn't match layout");
} // namespace star::graphics
