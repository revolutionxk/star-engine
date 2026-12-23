#pragma once

#include "star/core/types.hpp"
#include "star/rendering/view_mode.hpp"

namespace star::components {
    struct Camera;
    struct Transform;
} // namespace star::components

namespace star::rendering {
    class Viewport;

    using ViewId = u32;
    inline constexpr ViewId INVALID_VIEW = 0;

    struct RenderView {
        Viewport* viewport = nullptr;
        const components::Camera* camera = nullptr;
        const components::Transform* camera_transform = nullptr;
        ViewMode mode = ViewMode::Lit;
        bool draw_debug = false;
        bool enabled = true;
        bool is_capture = false;
    };
} // namespace star::rendering
