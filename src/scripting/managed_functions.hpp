#pragma once

#include "star/core/types.hpp"
#include "star/physics/physics_world.hpp"
#include "ui_functions.hpp"

namespace star::scripting {
    using Receive = void(void* context, const char* text, i32 size);

    struct ScriptContact {
        u64 entity{0};
        u64 other{0};
        Vector3 point;
        Vector3 normal;
        f32 speed{0.0f};
        u8 has_begun{0};
        u8 is_trigger{0};
    };

#define STAR_MANAGED_FUNCTIONS(X)                                                                                      \
    X(load_code,                                                                                                       \
      i32(const u8* code, i32 code_size, const u8* symbols, i32 symbols_size, void* context, Receive* receive))        \
    X(begin, void())                                                                                                   \
    X(end, void())                                                                                                     \
    X(create, void(u64 entity, u64 type, const char* values, i32 size))                                                \
    X(destroy, void(u64 entity, u64 type))                                                                             \
    X(continue_loading, void(const char* news, i32 size, void* context, Receive* receive))                             \
    X(end_loading, void())                                                                                             \
    X(update, void(f32 delta, f32 time))                                                                               \
    X(fixed_update, void(f32 delta, f32 time))                                                                         \
    X(touch, void(const ScriptContact* contacts, i32 count))                                                           \
    X(hear_animation, void(u64 entity, const char* name, i32 size))                                                    \
    X(break_joint, void(u64 entity))                                                                                   \
    X(tell_screen, void(const ScreenEvent* event))                                                                     \
    X(draw_gizmos, void(u64 entity, u64 type, const char* values, i32 size))                                           \
    X(values, void(u64 entity, u64 type, void* context, Receive* receive))                                             \
    X(set_values, void(u64 entity, u64 type, const char* values, i32 size))

    struct ManagedFunctions {
        template<typename Signature>
        using Pointer = Signature*;

#define STAR_POINTER(name, ...) Pointer<__VA_ARGS__> name{nullptr};
        STAR_MANAGED_FUNCTIONS(STAR_POINTER)
#undef STAR_POINTER
    };
} // namespace star::scripting
