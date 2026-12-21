#pragma once

#include <nlohmann/json.hpp>

namespace star::resources {
    struct Material;
    struct RawMaterial;
    struct RawModel;
    class ResourceManager;
    
    [[nodiscard]] nlohmann::json material_to_json(const Material& material, const ResourceManager& resources);
    [[nodiscard]] nlohmann::json material_to_json(const RawMaterial& material, const RawModel& model);
    void material_from_json(const nlohmann::json& document, Material& material, ResourceManager& resources);
} // namespace star::resources
