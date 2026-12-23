#pragma once

#include <span>

#include "star/core/types.hpp"

namespace star::graphics {
    void compile_metal_ahead(std::span<const u8> bytecode);
} // namespace star::graphics
