#pragma once

#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/scripting/script_host.hpp"

namespace star::scripting {
    struct RayHit {
        u64 entity{0};
        Vector3 point;
        Vector3 normal;
        f32 distance{0.0f};
    };

    inline constexpr i32 QUERY_COLUMNS = 6;

    struct QueryChunk {
        const u64* entities{nullptr};
        i32 count{0};
        void* columns[QUERY_COLUMNS]{};
    };

    struct NativeFunctions {
        template<typename Signature>
        using Pointer = Signature*;

#define STAR_NATIVE(name, ...) Pointer<__VA_ARGS__> name{nullptr};
#include "native_functions.inl"
#undef STAR_NATIVE
    };

    struct ScriptRequests {
        std::string scene;
        bool wants_to_quit{false};
        bool locks_mouse{false};
        reflection::TypeId type_being_added;
    };

    [[nodiscard]] NativeFunctions native_functions();
    void forget_queries();
    void set_native_context(const ScriptServices& services, ScriptRequests& requests);
} // namespace star::scripting
