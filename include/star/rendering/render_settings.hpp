#pragma once

#include <nlohmann/json_fwd.hpp>

#include "star/graphics/resource_handle.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "star/rendering/shadow_settings.hpp"

namespace star::resources {
    struct Texture;
} // namespace star::resources

namespace star::rendering {
    struct RenderSettings {
        PostProcessSettings post;
        ShadowSettings shadows;
        graphics::ResourceHandle<resources::Texture> environment{};
        f32 environment_intensity{1.0f};
    };

    [[nodiscard]] nlohmann::json to_json(const RenderSettings& value);
    void from_json(const nlohmann::json& j, RenderSettings& value);
} // namespace star::rendering
