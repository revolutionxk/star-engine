#pragma once

#include <functional>
#include <string>

#include "star/audio/audio_engine.hpp"
#include "star/core/types.hpp"
#include "star/ecs/type_query.hpp"
#include "star/math/math.hpp"
#include "star/scripting/script_host.hpp"

namespace star::scripting {
    struct RayHit {
        u64 entity{0};
        Vector3 point;
        Vector3 normal;
        f32 distance{0.0f};
    };

    struct Volume {
        i32 shape{0};
        Vector3 center;
        Quaternion rotation;
        Vector3 half_size;
        f32 radius{0.0f};
        f32 half_height{0.0f};
    };

    struct ScriptTouch {
        u64 finger{0};
        Vector2 position;
        Vector2 moved;
        f32 pressure{0.0f};
        u32 moment{0};
    };

    struct NativeFunctions {
        template<typename Signature>
        using Pointer = Signature*;

#define STAR_NATIVE(name, ...) Pointer<__VA_ARGS__> name{nullptr};
#include "native_functions.inl"
#undef STAR_NATIVE
    };

    struct ScriptRequests {
        SceneRequest scene;
        bool wants_to_quit{false};
        bool locks_mouse{false};
        reflection::TypeId type_being_added;
        std::function<void()> start_scripts;
    };

    [[nodiscard]] NativeFunctions native_functions();
    void forget_queries();
    void set_native_context(const ScriptServices& services, ScriptRequests& requests);
} // namespace star::scripting
