#include "star/animation/components/animator.hpp"
#include "star/animation/components/morphs.hpp"
#include "star/ecs/asset_fields.hpp"

namespace star::components {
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
        ecs::read_asset(j, "rig", value.rig, context, [&](const auto& id) { return context.resources.load_rig(id); });
        ecs::read_asset(j, "animation_graph", value.graph, context,
                        [&](const auto& id) { return context.resources.load_animation_graph(id); });
    }
} // namespace star::components
