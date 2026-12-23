#include "star/scene/components/terrain.hpp"

#include "star/ecs/asset_fields.hpp"

namespace star::components {
    nlohmann::json to_json(const Terrain& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        j["terrain"] = context.resources.id_of(value.terrain);
        auto& layers = j["layers"] = nlohmann::json::array();
        for (const auto layer : value.layers)
            layers.push_back({{"material", context.resources.id_of(layer)}});
        return j;
    }

    void from_json(const nlohmann::json& j, Terrain& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        ecs::read_asset(j, "terrain", value.terrain, context,
                        [&](const auto& id) { return context.resources.load_terrain(id); });
        const auto layers = j.find("layers");
        if (layers == j.end() || !layers->is_array())
            return;
        for (std::size_t i = 0; i < std::min(value.layers.size(), layers->size()); ++i)
            ecs::read_asset((*layers)[i], "material", value.layers[i], context,
                            [&](const auto& id) { return context.resources.load_material(id); });
    }
} // namespace star::components
