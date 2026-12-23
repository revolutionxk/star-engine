#include "metal_shaders.hpp"

#import <Metal/Metal.h>

#include <algorithm>
#include <string_view>

#include <bgfx/platform.h>

namespace star::graphics {
    void compile_metal_ahead(const std::span<const u8> bytecode) {
        const std::string_view text{reinterpret_cast<const char*>(bytecode.data()), bytecode.size()};
        const auto start = std::min(text.find("#include <metal_stdlib>"), text.find("using namespace metal;"));
        if (start == std::string_view::npos)
            return;
        @autoreleasepool {
            const auto device = (__bridge id<MTLDevice>) bgfx::getInternalData()->context;
            (void) [device newLibraryWithSource:@(text.data() + start) options:nil error:nil];
        }
    }
} // namespace star::graphics
