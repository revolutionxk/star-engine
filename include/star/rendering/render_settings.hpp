#pragma once

#include <nlohmann/json_fwd.hpp>

#include "star/core/handle.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "star/rendering/shadow_settings.hpp"

namespace star::ecs {
    struct WriteContext;
    struct ReadContext;
} // namespace star::ecs

namespace star::resources {
    struct Texture;
} // namespace star::resources

namespace star::rendering {
    struct RenderSettings {
        PostProcessSettings post;
        ShadowSettings shadows;
        Handle<resources::Texture> environment{};
        f32 environment_intensity{1.0f};
    };

    [[nodiscard]] nlohmann::json to_json(const RenderSettings& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, RenderSettings& value, ecs::ReadContext& context);
} // namespace star::rendering
