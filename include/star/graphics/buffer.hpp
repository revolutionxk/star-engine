#pragma once

#include <cstddef>

#include "star/core/types.hpp"

namespace star::graphics {
    struct BufferDescriptor {
        enum class Usage : u8 {
            Static,
            Dynamic
        };

        enum class Type : u8 {
            Vertex,
            Skin,
            Index16,
            Index32
        };

        std::size_t size_in_bytes{0};
        Usage usage{Usage::Static};
        Type type{Type::Vertex};
        const void* initial_data{nullptr};
    };

    struct Buffer;
} // namespace star::graphics
