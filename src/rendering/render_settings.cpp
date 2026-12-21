#include "star/rendering/render_settings.hpp"

#include "star/ecs/serialization.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/resource_resolver.hpp"

namespace star::rendering {
    nlohmann::json to_json(const RenderSettings& value) {
        nlohmann::json j;
        j["Post"] = ecs::to_json(value.post);
        j["Shadows"] = ecs::to_json(value.shadows);
        j["EnvironmentIntensity"] = value.environment_intensity;

        if (const auto* rm = resources::ResourceResolver::active())
            resources::write_asset_id(j, "Environment",
                                      {rm->texture_uuid(value.environment), rm->texture_name(value.environment)});
        return j;
    }

    void from_json(const nlohmann::json& j, RenderSettings& value) {
        ecs::from_json(j.value("Post", nlohmann::json::object()), value.post);
        ecs::from_json(j.value("Shadows", nlohmann::json::object()), value.shadows);
        value.environment_intensity = j.value("EnvironmentIntensity", value.environment_intensity);

        if (auto* rm = resources::ResourceResolver::active())
            value.environment =
                rm->get_or_load_texture(resources::read_asset_id(j, "Environment"), resources::TextureUse::Environment);
    }
} // namespace star::rendering
