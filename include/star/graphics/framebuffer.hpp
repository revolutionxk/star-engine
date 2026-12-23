#pragma once

#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"

namespace star::graphics {
    struct Framebuffer;
    struct Texture;

    struct FramebufferDescriptor {
        u32 width{0};
        u32 height{0};
        std::vector<Handle<Texture>> colors;
        Handle<Texture> depth{};
        void* window{nullptr};
        u32 layers{1};
    };
} // namespace star::graphics
