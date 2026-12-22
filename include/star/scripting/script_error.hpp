#pragma once

#include <string_view>

#include "star/core/result.hpp"
#include "star/core/types.hpp"

namespace star::scripting {
    enum class ScriptError : u8 {
        RuntimeMissing,
        RuntimeFailed,
        EngineMissing,
        CodeRejected,
    };

    [[nodiscard]] std::string_view describe(ScriptError error);
} // namespace star::scripting
