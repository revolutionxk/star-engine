#include "star/animation/components/animator.hpp"
#include "star/animation/components/morphs.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::components {
    template<typename T, typename Load>
    static void read_asset(const nlohmann::json& j, const char* key, Handle<T>& handle, ecs::ReadContext& context,
                           const Load& load) {
        if (!j.contains(key))
            return;
        const auto id = j.value(key, resources::AssetId{});
        if (id.is_empty()) {
            handle = {};
            return;
        }
        if (const auto asset = load(id)) {
            handle = *asset;
        } else {
            handle = context.resources.missing<T>(id);
            context.report("'" + std::string{key} + "' is missing, " + describe(asset.error()));
        }
    }

    nlohmann::json to_json(const Morphs& value, const ecs::WriteContext&) {
        return value.weights.empty() ? nlohmann::json::object() : nlohmann::json(value.weights);
    }

    void from_json(const nlohmann::json& j, Morphs& value, ecs::ReadContext& context) {
        value.weights.clear();
        for (const auto& [name, weight] : j.items())
            if (weight.is_number())
                value.weights[name] = weight.get<f32>();
            else
                context.report("'" + name + "' is not a number");
    }

    nlohmann::json to_json(const Animator& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        j["rig"] = context.resources.id_of(value.rig);
        if (value.graph.is_valid())
            j["animation_graph"] = context.resources.id_of(value.graph);
        return j;
    }

    void from_json(const nlohmann::json& j, Animator& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        read_asset(j, "rig", value.rig, context, [&](const auto& id) { return context.resources.load_rig(id); });
        read_asset(j, "animation_graph", value.graph, context,
                   [&](const auto& id) { return context.resources.load_animation_graph(id); });
    }
} // namespace star::components
